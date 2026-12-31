#!/usr/bin/python3
"""Ollama for the tests: "ollama serve" answers like the real one. The first download of a model is cut in the middle."""
import json, os, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = "/tmp/vok-e2e/"
MODELS = os.path.expanduser("~/.ollama/models/manifests/registry.ollama.ai/library/")
loaded = []


def models():
    return [folder + ":" + tag for folder in (os.listdir(MODELS) if os.path.isdir(MODELS) else []) for tag in os.listdir(MODELS + folder)]


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def body(self):
        body = json.loads(self.rfile.read(int(self.headers.get("Content-Length") or 0)) or b"{}")
        with open(HERE + "ollama.log", "a") as f:
            f.write(json.dumps({"method": self.command, "path": self.path, "body": body}) + "\n")
        return body

    def send(self, value, status=200):
        body = json.dumps(value).encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        self.send({"/api/version": {"version": "9.9.9"}, "/api/tags": {"models": [{"name": one, "size": 800000000} for one in models()]},
                   "/api/ps": {"models": [{"name": one, "size": 1200000000} for one in loaded]},
                   "/v1/models": {"data": [{"id": one} for one in models()]}}.get(self.path, {}))

    def do_DELETE(self):
        name, tag = self.body()["model"].split(":")
        os.remove(MODELS + name + "/" + tag)
        self.send({})

    def do_POST(self):
        body = self.body()
        name = body["model"]
        if self.path == "/api/pull":
            self.send_response(200)
            self.end_headers()
            first = not os.path.exists(HERE + "cut")
            for part in range(0 if first else 4, 11):
                self.wfile.write((json.dumps({"status": "pulling", "digest": "sha256:1", "total": 800000000, "completed": 80000000 * part}) + "\n").encode())
                time.sleep(.3)
                if first and part == 5:
                    open(HERE + "cut", "w").close()
                    self.wfile.write(b'{"error":"max retries exceeded: Get \\"https://r2.example/blob?X-Amz-Signature=bi-mat\\": connection reset by peer"}\n')
                    return
            os.makedirs(MODELS + name.split(":")[0], exist_ok=True)
            open(MODELS + name.replace(":", "/"), "w").close()
            self.wfile.write(b'{"status":"verifying sha256 digest"}\n{"status":"success"}\n')
        elif self.path == "/api/generate":
            loaded.clear()
            self.send({})
        else:
            loaded[:] = [name]
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.end_headers()
            for word in ("Chào ", "bạn, ", "mình ", "khoẻ."):
                self.wfile.write(("data: %s\n\n" % json.dumps({"choices": [{"delta": {"content": word}}]})).encode())
                time.sleep(.05)
            self.wfile.write(b"data: [DONE]\n\n")


host, port = os.environ["OLLAMA_HOST"].split(":")
time.sleep(1)
ThreadingHTTPServer((host, int(port)), Handler).serve_forever()
