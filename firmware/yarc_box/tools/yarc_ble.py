#!/usr/bin/env python3
# ─────────────────────────────────────────────────────────────────────────────
# @file    yarc_ble.py
# @brief   Testwerkzeug für das Bluetooth-Protokoll der Box (docs/BLE-Protokoll.md),
#          ersetzt die App, bis deren Seite steht (Schritt 5d).
# @layer   Werkzeug (läuft auf dem Mac, nicht auf der Box)
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
#
# Einrichten (einmal, aus firmware/yarc_box):
#   python3 -m venv tools/.venv && tools/.venv/bin/pip install bleak
# Aufruf:
#   tools/.venv/bin/python tools/yarc_ble.py scan
#   tools/.venv/bin/python tools/yarc_ble.py info
#   tools/.venv/bin/python tools/yarc_ble.py lock restart
#   tools/.venv/bin/python tools/yarc_ble.py watch
#   tools/.venv/bin/python tools/yarc_ble.py shell     (eine Verbindung, mehrere Befehle)
#
# Die Box muss sichtbar sein: Haupttaster beim Einschalten ≥ 3 s halten.
# Beim ersten Verbinden fragt macOS nach der PIN, die die Box anzeigt.
# CBOR ist hier selbst geschrieben (wenige Zeilen), damit nur bleak nötig ist.
# ─────────────────────────────────────────────────────────────────────────────
import argparse
import asyncio
import json
import struct
import sys
import time
import zlib

from bleak import BleakClient, BleakScanner

BASE = "5941{:04x}-5243-4232-8f00-7961726332de"
SERVICE = BASE.format(0)
REQUEST = BASE.format(1)
EVENT = BASE.format(2)
BULK = BASE.format(3)

# Schlüssel, die die Box kennt (BLE-Protokoll 5). Der Rest (Karten, Medien,
# Finale, Skin) bleibt in der App und wird vor dem Senden entfernt.
BOX_KEYS = {"schema", "id", "title", "settings", "waypoints"}
BOX_SETTINGS = {"language", "units", "maxAttemptsTotal", "rescueCode", "timeFmt", "dateFmt", "autoNext"}
BOX_WAYPOINT = {"title", "lat", "lon", "radius", "maxAttempts", "timeWindow", "messages"}


def box_adventure(adv):
    """App-JSON auf die Felder der Box kürzen (wie es die App vor dem Senden tut)."""
    out = {k: v for k, v in adv.items() if k in BOX_KEYS}
    out["settings"] = {k: v for k, v in adv.get("settings", {}).items() if k in BOX_SETTINGS}
    out["waypoints"] = [{k: v for k, v in w.items() if k in BOX_WAYPOINT} for w in adv.get("waypoints", [])]
    return out


# ── CBOR (RFC 8949), nur was das Protokoll braucht ──────────────────────────

def _head(major, arg):
    if arg < 24:
        return bytes([major << 5 | arg])
    for info, size in ((24, 1), (25, 2), (26, 4), (27, 8)):
        if arg < 1 << (8 * size):
            return bytes([major << 5 | info]) + arg.to_bytes(size, "big")
    raise ValueError("zu groß")


def cbor_dumps(v):
    """Python-Wert → CBOR."""
    if v is None:
        return b"\xf6"
    if v is True:
        return b"\xf5"
    if v is False:
        return b"\xf4"
    if isinstance(v, int):
        return _head(0, v) if v >= 0 else _head(1, -1 - v)
    if isinstance(v, float):
        return b"\xfb" + struct.pack(">d", v)
    if isinstance(v, str):
        b = v.encode()
        return _head(3, len(b)) + b
    if isinstance(v, (bytes, bytearray)):
        return _head(2, len(v)) + bytes(v)
    if isinstance(v, (list, tuple)):
        return _head(4, len(v)) + b"".join(cbor_dumps(x) for x in v)
    if isinstance(v, dict):
        return _head(5, len(v)) + b"".join(cbor_dumps(k) + cbor_dumps(x) for k, x in v.items())
    raise TypeError(type(v))


def cbor_loads(data):
    """CBOR → Python-Wert."""
    v, pos = _load(data, 0)
    return v


def _load(d, p):
    ib = d[p]
    p += 1
    major, info = ib >> 5, ib & 31
    if major == 7:
        if info == 20:
            return False, p
        if info == 21:
            return True, p
        if info == 22:
            return None, p
        if info == 25:
            return struct.unpack(">e", d[p:p + 2])[0], p + 2
        if info == 26:
            return struct.unpack(">f", d[p:p + 4])[0], p + 4
        if info == 27:
            return struct.unpack(">d", d[p:p + 8])[0], p + 8
        raise ValueError(f"einfacher Wert {info}")
    if info < 24:
        arg = info
    elif info <= 27:
        n = 1 << (info - 24)
        arg = int.from_bytes(d[p:p + n], "big")
        p += n
    else:
        raise ValueError("unbestimmte Länge")
    if major == 0:
        return arg, p
    if major == 1:
        return -1 - arg, p
    if major == 2:
        return bytes(d[p:p + arg]), p + arg
    if major == 3:
        return d[p:p + arg].decode(), p + arg
    if major == 4:
        out = []
        for _ in range(arg):
            x, p = _load(d, p)
            out.append(x)
        return out, p
    if major == 5:
        out = {}
        for _ in range(arg):
            k, p = _load(d, p)
            x, p = _load(d, p)
            out[k] = x
        return out, p
    raise ValueError(f"Tag/Typ {major}")


# ── Verbindung ──────────────────────────────────────────────────────────────

def show(obj):
    """Antwort lesbar ausgeben (Byte-Strings als Hex)."""
    def conv(x):
        if isinstance(x, bytes):
            return x.hex()
        if isinstance(x, dict):
            return {k: conv(v) for k, v in x.items()}
        if isinstance(x, list):
            return [conv(v) for v in x]
        return x
    print(json.dumps(conv(obj), ensure_ascii=False, indent=2))


class Box:
    """Eine Verbindung zur Box mit Anfrage/Antwort und Ereignissen."""

    def __init__(self, client):
        self.client = client
        self.next_id = 1
        self.waiting = {}  # id → Future
        self.parts = {}    # id → Liste der Teile
        self.events = asyncio.Queue()

    def on_notify(self, _char, data):
        try:
            msg = cbor_loads(bytes(data))
        except Exception as e:  # noqa: BLE001 – Werkzeug, Fehler nur anzeigen
            print("kaputte Nachricht:", bytes(data).hex(), e)
            return
        if "part" in msg:  # geteilte Antwort zusammensetzen (BLE-Protokoll 2.1)
            lst = self.parts.setdefault(msg["id"], [None] * msg["parts"])
            lst[msg["part"]] = msg["data"]
            if None in lst:
                return
            rid = msg["id"]
            whole = b"".join(self.parts.pop(rid))
            try:
                msg = cbor_loads(whole)
            except Exception as e:  # noqa: BLE001 – Fehler gleich melden statt Zeitüberschreitung
                print(f"Antwort {rid} nicht lesbar ({e}): {whole.hex()}")
                if rid in self.waiting:
                    self.waiting.pop(rid).set_exception(RuntimeError("Antwort nicht lesbar"))
                return
        if "id" in msg and msg["id"] in self.waiting:
            self.waiting.pop(msg["id"]).set_result(msg)
        else:
            self.events.put_nowait(msg)

    async def request(self, cmd, **args):
        rid = self.next_id
        self.next_id += 1
        fut = asyncio.get_running_loop().create_future()
        self.waiting[rid] = fut
        await self.client.write_gatt_char(REQUEST, cbor_dumps({"id": rid, "cmd": cmd, **args}), response=True)
        return await asyncio.wait_for(fut, 10)


LOG_RESULTS = ["gezählt", "nicht gezählt", "erreicht", "geschafft", "zu früh", "zu spät", "kein GPS",
               "GPS ungenau", "gesperrt"]


def parse_value(s):
    """Wert aus „key=wert“: true/false, Zahl oder Text."""
    if s in ("true", "false"):
        return s == "true"
    for conv in (int, float):
        try:
            return conv(s)
        except ValueError:
            pass
    return s


def show_log(resp):
    """Protokolleinträge (je 32 Byte, Format LogEntry) als Tabelle."""
    data = resp.get("entries", b"")
    print(f"Einträge {resp['from']}–{resp['from'] + resp['count'] - 1} von {resp['total']}")
    for i in range(len(data) // 32):
        utc, lat, lon, dist, wp, res, sats, hdop10, vsys, flags, left, _ = struct.unpack(
            "<IiiIBBBBHBB8s", data[i * 32:(i + 1) * 32])
        when = time.strftime("%d.%m. %H:%M", time.localtime(utc)) if utc else "--.--. --:--"
        pos = f"{lat / 1e7:.5f} {lon / 1e7:.5f}" if flags & 4 else "(keine Position)"
        print(f"{resp['from'] + i:4d} {when} WP{wp + 1} {LOG_RESULTS[res] if res < 9 else res:14s} "
              f"{dist:6d} m  {sats:2d} Sat HDOP {hdop10 / 10:.1f}  {pos}  "
              f"{'USB' if vsys == 0 else f'{vsys / 1000:.2f} V'}{'  SIM' if flags & 1 else ''}")


async def run(box, cmd, arg=None):
    """Einen Befehl ausführen und die Antwort (bei lock auch den Countdown) zeigen."""
    if cmd == "config":
        show(await box.request("getConfig"))
    elif cmd == "set":  # set brightness=200 language=fr
        values = {k: parse_value(v) for k, _, v in (x.partition("=") for x in (arg or "").split())}
        show(await box.request("setConfig", values=values))
    elif cmd == "log":  # log [from] [count]
        parts = (arg or "").split()
        frm = int(parts[0]) if parts else 0
        cnt = int(parts[1]) if len(parts) > 1 else 50
        resp = await box.request("logRead", **{"from": frm, "count": cnt})
        show_log(resp) if resp.get("ok") else show(resp)
    elif cmd == "gps":  # gps [sekunden]
        show(await box.request("gpsTest", on=True))
        end = time.time() + (int(arg) if arg else 20)
        while time.time() < end:
            try:
                ev = await asyncio.wait_for(box.events.get(), 3)
            except asyncio.TimeoutError:
                continue
            if ev.get("ev") == "gps":
                print(f"{'Fix' if ev['valid'] else 'kein Fix'} {'3D' if ev['fix3d'] else '  '} "
                      f"{ev['sats']:2d} Sat HDOP {ev['hdop']:.1f}  {ev['lat']:.6f} {ev['lon']:.6f}"
                      f"{'  SIM' if ev['simulated'] else ''}")
        show(await box.request("gpsTest", on=False))
    elif cmd == "servo":  # servo 1500
        show(await box.request("servoMove", us=int(arg)))
    elif cmd == "servosave":  # servosave closed 1100
        which, _, us = (arg or "").partition(" ")
        show(await box.request("servoSave", which=which, us=int(us)))
    elif cmd == "servoend":
        show(await box.request("servoEnd"))
    elif cmd == "timing":  # timing <vorlauf ms> [halten ms]  (nur Entwicklung)
        parts = (arg or "").split()
        args = {"leadMs": int(parts[0])} if parts else {}
        if len(parts) > 1:
            args["holdMs"] = int(parts[1])
        if len(parts) > 2:
            args["moveMs"] = int(parts[2])
        show(await box.request("servoTiming", **args))
    elif cmd == "servotest":
        show(await box.request("servoTest"))
    elif cmd == "test":  # test display|buzzer|led
        show(await box.request("test", what=arg or "buzzer"))
    elif cmd == "adv":  # adv send <datei.json> | adv read
        sub, _, path = (arg or "").partition(" ")
        if sub == "send":
            with open(path, encoding="utf-8") as f:
                data = cbor_dumps(box_adventure(json.load(f)))
            print(f"{len(data)} Byte CBOR, CRC32 {zlib.crc32(data):08x}")
            show(await box.request("adventureBegin", size=len(data), crc32=zlib.crc32(data)))
            chunk = max(20, box.client.mtu_size - 3 - 4)  # 4 Byte Offset je Block
            for off in range(0, len(data), chunk):
                block = off.to_bytes(4, "little") + data[off:off + chunk]
                await box.client.write_gatt_char(BULK, block, response=False)
            await asyncio.sleep(0.3)  # letzte Blöcke ohne Antwort ankommen lassen
            show(await box.request("adventureCommit"))
        elif sub == "read":
            show(await box.request("adventureRead"))
        else:
            print("Aufruf: adv send <datei.json> | adv read")
    elif cmd == "sim":  # sim <lat> <lon> [show|play]
        parts = (arg or "").split()
        show(await box.request("simulate", lat=float(parts[0]), lon=float(parts[1]),
                               mode=parts[2] if len(parts) > 2 else "show"))
    elif cmd == "trigger":
        show(await box.request("trigger"))
        try:  # Ergebnis kommt als Ereignis
            while True:
                ev = await asyncio.wait_for(box.events.get(), 5)
                if ev.get("ev") == "result":
                    print(" | ".join(ev["lines"]), f"   ({ev['outcome']}, {ev['distanceM']} m)")
                    break
                show(ev)
        except asyncio.TimeoutError:
            print("kein Ergebnis")
    elif cmd == "simend":
        show(await box.request("simulateEnd"))
    elif cmd == "time":
        show(await box.request("setTime", utc=int(time.time())))
    elif cmd == "lock":
        show(await box.request("lock", mode=arg or "continue"))
        print("Countdown läuft …")
        while True:  # bis „locked“, „lockCancelled“ oder „lockFailed“
            ev = await asyncio.wait_for(box.events.get(), 30)
            show(ev)
            if ev.get("ev") in ("locked", "lockCancelled", "lockFailed"):
                break
    elif cmd == "cancel":
        show(await box.request("cancelLock"))
    elif cmd == "raw":
        msg = json.loads(arg)
        show(await box.request(msg.pop("cmd"), **msg))
    else:
        show(await box.request(cmd))


async def shell(box):
    """Mehrere Befehle über eine Verbindung. Ereignisse erscheinen zwischendurch."""
    print("Verbunden. Befehle: info, status, config, set k=v …, log [von] [anzahl], gps [s], servo <µs>, "
          "servosave closed|open <µs>, servotest, servoend, timing <vorlauf> [halten] [fahrt], test display|buzzer|led, adv send <json>|read, "
          "sim <lat> <lon> [show|play], trigger, simend, time, "
          "lock [continue|restart], cancel, open, release, reboot, raw <json>, ende")
    loop = asyncio.get_running_loop()

    async def print_events():
        while True:
            ev = await box.events.get()
            print("\nEreignis:", end=" ")
            show(ev)

    printer = asyncio.create_task(print_events())
    try:
        while True:
            line = (await loop.run_in_executor(None, input, "yarc-ble> ")).strip()
            if not line:
                continue
            if line in ("ende", "exit", "quit"):
                break
            cmd, _, arg = line.partition(" ")
            try:
                if cmd in ("lock", "gps", "trigger"):  # Ereignisse liest der Befehl selbst
                    printer.cancel()
                    await run(box, cmd, arg or None)
                    printer = asyncio.create_task(print_events())
                else:
                    await run(box, cmd, arg or None)
            except Exception as e:  # noqa: BLE001 – Werkzeug: Fehler zeigen, weitermachen
                print("Fehler:", e)
            if not box.client.is_connected:
                print("Verbindung getrennt")
                break
    finally:
        printer.cancel()


async def find(name):
    print("Suche Box … (Haupttaster beim Einschalten ≥ 3 s halten)")
    devices = await BleakScanner.discover(timeout=10, return_adv=True, service_uuids=[SERVICE])
    found = [(d, adv) for d, adv in devices.values() if (d.name or adv.local_name or "").startswith("YARC")]
    if name:
        found = [(d, a) for d, a in found if (d.name or a.local_name) == name]
    return found


async def main():
    ap = argparse.ArgumentParser(description="YARC-Box über Bluetooth testen")
    ap.add_argument("--name", help="Name der Box, z. B. YARC-3F2A (Standard: die erste gefundene)")
    ap.add_argument("cmd", help="scan | shell | info | status | config | set | log | gps | servo | servosave | "
                                "servotest | servoend | test | adv | sim | trigger | simend | time | lock | cancel | open | release | reboot | "
                                "watch | raw")
    ap.add_argument("arg", nargs="*")
    a = ap.parse_args()
    a.arg = " ".join(a.arg) or None  # z. B. „set brightness=200 language=fr“

    found = await find(a.name)
    if a.cmd == "scan":
        for d, adv in found:
            owner = adv.manufacturer_data.get(0xFFFF, b"\0")[:1] == b"\x01"
            print(f"{d.name or adv.local_name}  {d.address}  RSSI {adv.rssi}  Besitzer: {'ja' if owner else 'nein'}")
        if not found:
            print("keine Box gefunden")
        return
    if not found:
        sys.exit("keine Box gefunden")
    dev = found[0][0]
    print(f"Verbinde mit {dev.name} … (beim ersten Mal: PIN von der Box im macOS-Dialog eingeben)")
    async with BleakClient(dev, timeout=20) as client:
        box = Box(client)
        await client.start_notify(EVENT, box.on_notify)
        await box.request("setTime", utc=int(time.time()))  # wie die App nach jedem Verbinden
        if a.cmd == "watch":
            print("Ereignisse (Strg+C beendet):")
            while True:
                show(await box.events.get())
        elif a.cmd == "shell":
            await shell(box)
        else:
            await run(box, a.cmd, a.arg)
        await asyncio.sleep(0.3)  # letzte Ereignisse abholen
        while not box.events.empty():
            show(box.events.get_nowait())


if __name__ == "__main__":
    asyncio.run(main())
