"""Exercise a profiling build in ACE-DL and compare visible VRAM with the cave.

Run from code/ after make with NM2GX_PROFILE=1. Pass the emulator executable
as the only argument. Uses a separate emulator instance with default settings.
"""
import json
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time


def api(cmd, **args):
    with socket.create_connection(("127.0.0.1", 16138), timeout=5) as client:
        client.sendall(json.dumps(dict(cmd=cmd, **args)).encode())
        return json.load(client.makefile("rb"))


def ram(address, size):
    return bytes(api("readMemory", address=address, size=size, memType="ram")["bytes"])


def symbol(path, name):
    pattern = rf"^\s*([0-9a-fA-F]{{8}})\s+(?:\d+\s+)?_{name}\b"
    match = re.search(pattern, Path(path).read_text(), re.M)
    if not match:
        raise ValueError(f"Missing {name} in {path}. Rebuild with NM2GX_PROFILE=1.")
    return int(match[1], 16)


def check_floor(cave, x, y):
    # Ignore the hidden word on aligned frames. The remaining words
    # include both partly visible edges when fine scrolling is active.
    vram = b"".join(ram(0xc000 + i * 2048, 2048) for i in range(8))
    start = (x + 7) // 8 * 2
    for line in range(y, y + 160):
        for col in range(start + (0 if x % 8 else 2), start + 78):
            block = cave[line // 16 * 16 + col // 8]
            src = 512 + block * 128 + line % 16 * 8 + col % 8
            dst = line % 8 * 2048 + (line // 8 * 78 + col) % 2048
            if vram[dst] != cave[src]:
                raise ValueError(f"Floor mismatch at world byte {col}, line {line}")


def is_player(sprite):
    return any(1 <= ink <= 4 for ink in sprite["bitmap"][:128])


def check_sprites(cave, masks, bodies, heads, x, y):
    # After key release the player is idle. Derive each pair's visibility
    # directly from the original depth layers at the ASIC sprite position.
    sprites = api("getStatus")["asic"]["sprites"]
    prev_y = 256
    players = []
    for slot in range(9):
        sprite = sprites[f"sprite{slot}"]
        if not sprite["magX"]:
            continue
        if sprite["posY"] > prev_y:
            raise ValueError(f"Wrong depth order at slot {slot}")
        prev_y = sprite["posY"]
        player = is_player(sprite)
        if player:
            players.append(slot)
        if bytes(sprite["bitmap"][:128]) not in heads[not player]:
            raise ValueError(f"Invalid sprite head in slot {slot}")
        left = x + sprite["posX"] // 2
        top = y + sprite["posY"]  # 8-row playfield offset cancels head height
        body = bodies[not player]
        for i, pixel in enumerate(sprite["bitmap"][128:]):
            px, py = left + i % 16, top + i // 16
            block = cave[py // 16 * 16 + px // 32]
            offset = block * 32 + py % 16 * 2
            bits = masks[offset + 1]
            if py // 8 != top // 8:
                bits |= masks[offset]
            expected = 0 if bits & (1 << (px // 4 % 8)) else body[i]
            if pixel != expected:
                raise ValueError(f"Sprite {slot} mismatch at {px},{py}: {pixel} vs {expected}")

    if len(players) != 1:
        raise ValueError(f"Expected one player, got slots {players}")
    return players[0]


def exercise():
    stats = symbol("obj/nm2gx.map", "g_profile_stats")
    cam_x = symbol("obj/lib/scroll.rst", "g_world_x")
    cam_y = symbol("obj/lib/scroll.rst", "g_world_y")
    for _ in range(60):
        time.sleep(0.5)
        try:
            sprites = api("getStatus")["asic"]["sprites"]
            if any(s["magX"] and s["posX"] == 304 and s["posY"] == 80 and is_player(s)
                   for s in sprites.values()):
                break
        except ConnectionError:
            continue
    else:
        raise RuntimeError("Game did not start")

    cave = ram(0x8800, 512) + ram(0x8a00, 2048) + ram(0x9200, 2048)
    masks = ram(0x9a00, 1024)
    bodies = ram(0xa200, 128), ram(0xa800, 128)
    heads = [{art[i:i+128] for i in range(0, 1024, 128)}
             for art in (ram(0x9e00, 1024), ram(0xa400, 1024))]
    positions = set()
    player_slots = set()
    for keys in "idle D U DR UL DR UL R L DR DL UR UL DR DR DL DL UR UL UL".split():
        first = 255 - ("U" in keys) - 2 * ("R" in keys) - 4 * ("D" in keys)
        api("setKeyboardMatrix", lines=[first, 255 - ("L" in keys)] + [255]*8, frame=64)
        time.sleep(1.5)
        x = int.from_bytes(ram(cam_x, 2), "little")
        y = int.from_bytes(ram(cam_y, 2), "little")
        positions.add((x, y))
        check_floor(cave, x, y)
        slot = check_sprites(cave, masks, bodies, heads, x, y)
        player_slots.add(slot)
        overruns, skipped, peak = struct.unpack("<HHB", ram(stats, 5))
        print(keys, x, y, "player", slot, "overruns", overruns, "skipped", skipped, "peak", peak, flush=True)
    if len(positions) < 4 or len(player_slots) < 2 or overruns or skipped:
        raise RuntimeError("Check movement and frame budget")


if __name__ == "__main__":
    exe = Path(sys.argv[1]).resolve()
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 16138))
    proc = subprocess.Popen([exe, "-skipConfigFile", "-crtc", "3",
                             Path("nm2gx.dsk").resolve(), "-autoRunFile", "NM2GX",
                             "-enable_webapi", "-web_port", "16138"], cwd=exe.parent,
                            stdout=subprocess.DEVNULL)
    try:
        exercise()
    finally:
        proc.terminate()
        proc.wait()
