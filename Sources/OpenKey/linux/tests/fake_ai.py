#!/usr/bin/env python3
"""An AI service on this computer for the tests: answers like an OpenAI compatible server, and writes down what it was asked"""
import json, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

LOG = "/tmp/vok-e2e/ai.log"


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def note(self, body):
        with open(LOG, "a") as f:
            f.write(json.dumps({"path": self.path, "auth": self.headers.get("Authorization"), "body": body}, ensure_ascii=False) + "\n")

    def send(self, status, body, kind="application/json"):
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        self.note(None)
        self.send(200, json.dumps({"data": [{"id": "thu-nghiem-1"}, {"id": "thu-nghiem-2"}]}).encode())

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.note(body)
        asked = json.dumps(body, ensure_ascii=False)
        if "sai key" in asked:
            self.send(401, b'{"error":{"message":"Incorrect API key provided"}}')
            return
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.end_headers()
        words = ["Kính ", "gửi ", "anh ", "chị,\n", "cảm ơn ", "vì ", "đã ", "chờ."]
        if "chậm" in asked:
            words = ["từng chữ "] * 200
        for word in words:
            try:
                self.wfile.write(("data: %s\n\n" % json.dumps({"choices": [{"delta": {"content": word}}]})).encode())
                self.wfile.flush()
            except OSError:
                with open(LOG, "a") as f:
                    f.write('"stopped"\n')
                return
            time.sleep(.05)
        self.wfile.write(b"data: [DONE]\n\n")


ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), Handler).serve_forever()
