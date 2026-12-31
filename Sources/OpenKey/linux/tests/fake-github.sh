#!/bin/bash
# Only inside a container, as root: this machine answers as GitHub, with a release that is newer than any (test_updater.py), and as the
# places Ollama and its models come from (test_local_ai.py). "Ollama" is fake_ollama.py.
set -e
[ -f /.dockerenv ] || { echo "only in a container" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
hosts="api.github.com github.com objects.githubusercontent.com registry.ollama.ai"
file=ollama-linux-$(dpkg --print-architecture).tar.zst
mkdir -p /tmp/github/repos/{ntanvinh/OpenKey,ollama/ollama}/releases && cd /tmp/github
openssl req -x509 -newkey rsa:2048 -nodes -keyout key.pem -out cert.pem -days 2 -subj /CN=api.github.com \
    -addext "subjectAltName=$(printf 'DNS:%s,' $hosts | sed 's/,$//')" 2>/dev/null
cat cert.pem >> /etc/ssl/certs/ca-certificates.crt
echo "127.0.0.1 $hosts" >> /etc/hosts
echo '{"tag_name":"v99.1.0","assets":[{"name":"VOpenKey-99.1.0-linux-amd64.deb"}]}' > repos/ntanvinh/OpenKey/releases/latest

mkdir -p package/bin package/lib/ollama/cuda_v13 ollama/ollama/releases/download/v9.9.9 v2/library/thu-nghiem/manifests
install -m755 "$here/fake_ollama.py" package/bin/ollama
echo gpu > package/lib/ollama/cuda_v13/libggml-cuda.so
echo cpu > package/lib/ollama/libggml-cpu.so
tar --zstd -cf "ollama/ollama/releases/download/v9.9.9/$file" -C package bin lib
printf '{"tag_name":"v9.9.9","assets":[{"name":"%s","size":%s,"digest":"sha256:%s","browser_download_url":"https://github.com/ollama/ollama/releases/download/v9.9.9/%s"}]}' \
    "$file" "$(stat -c %s "ollama/ollama/releases/download/v9.9.9/$file")" "$(sha256sum "ollama/ollama/releases/download/v9.9.9/$file" | cut -d' ' -f1)" "$file" \
    > repos/ollama/ollama/releases/latest
echo '{"config":{"size":1000},"layers":[{"size":800000000},{"size":9000}]}' > v2/library/thu-nghiem/manifests/1b
chmod -R a+rwX repos
cat > server.py <<'END'
import http.server, ssl
class Handler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.headers["Host"] == "github.com": #as the real one: the files are on another server
            self.send_response(302)
            self.send_header("Location", "https://objects.githubusercontent.com" + self.path)
            self.end_headers()
        else:
            super().do_GET()
server = http.server.ThreadingHTTPServer(("127.0.0.1", 443), Handler)
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain("cert.pem", "key.pem")
server.socket = context.wrap_socket(server.socket, server_side=True)
server.serve_forever()
END
nohup python3 server.py >/tmp/github/log 2>&1 &
