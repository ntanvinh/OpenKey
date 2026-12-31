#!/usr/bin/env python3
"""A stand-in for the Codex program: signed in, one model, writes a text or makes a picture"""
import json, os, struct, sys, time, zlib

args = sys.argv[1:]
with open("/tmp/vok-e2e/codex.log", "a") as f:
    f.write(json.dumps({"args": args, "folder": os.getcwd(), "files": os.listdir(".")}) + "\n")
if args[:2] == ["login", "status"]:
    print("Logged in using ChatGPT", file=sys.stderr)
elif args[:2] == ["debug", "models"]:
    print(json.dumps({"models": [{"slug": "gpt-thu", "display_name": "GPT Thử", "description": "", "visibility": "list", "priority": 1,
                                  "supported_reasoning_levels": [{"effort": "low"}, {"effort": "high"}], "default_reasoning_level": "low"}]}))
elif args[:1] == ["exec"]:
    asked = sys.stdin.read()
    if "mãi mãi" in asked:
        open("/tmp/vok-e2e/codex.pid", "w").write(str(os.getpid()))
        time.sleep(100)
    if "--json" not in args:
        print("Câu trả lời từ Codex giả")
        sys.exit()
    thread = "0199aaaa-1111-2222-3333-444455556666"
    folder = os.path.expanduser("~/.codex/generated_images/" + thread)
    os.makedirs(folder, exist_ok=True)
    w, h = 640, 480
    rows = b"".join(b"\0" + b"".join(bytes((x * 255 // w, y * 255 // h, 160)) for x in range(w)) for y in range(h))
    chunk = lambda name, data: struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    with open(folder + "/ig_1.png", "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    for event in ({"type": "thread.started", "thread_id": thread}, {"type": "turn.started"},
                  {"type": "item.completed", "item": {"id": "1", "type": "agent_message", "text": "Done"}}, {"type": "turn.completed", "usage": {}}):
        print(json.dumps(event), flush=True)
