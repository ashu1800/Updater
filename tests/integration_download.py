import hashlib
import http.server
import os
import pathlib
import socketserver
import subprocess
import sys
import tempfile
import threading
import urllib.parse


class RangeHandler(http.server.BaseHTTPRequestHandler):
    payload = b""
    support_range = True
    omit_content_range = False

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path != "/payload.bin":
            self.send_error(404)
            return

        range_header = self.headers.get("Range")
        if self.support_range and range_header:
            unit, _, byte_range = range_header.partition("=")
            start_text, _, end_text = byte_range.partition("-")
            if unit != "bytes" or not start_text or not end_text:
                self.send_error(416)
                return
            start = int(start_text)
            end = int(end_text)
            body = self.payload[start : end + 1]
            self.send_response(206)
            self.send_header("Content-Length", str(len(body)))
            if not self.omit_content_range:
                self.send_header("Content-Range", f"bytes {start}-{end}/{len(self.payload)}")
            self.end_headers()
            self.wfile.write(body)
            return

        self.send_response(200)
        self.send_header("Content-Length", str(len(self.payload)))
        self.end_headers()
        self.wfile.write(self.payload)

    def log_message(self, format, *args):
        return


def run_server(payload, support_range, omit_content_range=False):
    handler = type("Handler", (RangeHandler,), {})
    handler.payload = payload
    handler.support_range = support_range
    handler.omit_content_range = omit_content_range
    server = socketserver.ThreadingTCPServer(("127.0.0.1", 0), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server


def run_case(updater, support_range, omit_content_range=False):
    payload = (b"0123456789abcdef" * 320 * 1024) + b"tail"
    server = run_server(payload, support_range, omit_content_range)
    try:
        with tempfile.TemporaryDirectory() as temp_dir:
            temp_path = pathlib.Path(temp_dir)
            old_target = temp_path / "target.exe"
            launched = temp_path / "launched.txt"
            launcher = temp_path / "launcher.cmd"
            old_target.write_bytes(b"old")
            launcher.write_text(f"@echo off\r\necho launched>\"{launched}\"\r\n", encoding="ascii")

            sha256 = hashlib.sha256(payload).hexdigest()
            url = f"http://127.0.0.1:{server.server_address[1]}/payload.bin"
            result = subprocess.run(
                [
                    str(updater),
                    "--url",
                    url,
                    "--sha256",
                    sha256,
                    "--target",
                    str(old_target),
                    "--launch",
                    str(launcher),
                    "--timeout",
                    "30",
                ],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                timeout=60,
            )
            if result.returncode != 0:
                raise AssertionError(f"updater returned {result.returncode}")
            if old_target.read_bytes() != payload:
                raise AssertionError("target payload mismatch")
    finally:
        server.shutdown()
        server.server_close()


def main():
    if len(sys.argv) != 2:
        print("usage: integration_download.py <updater.exe>", file=sys.stderr)
        return 2
    updater = pathlib.Path(sys.argv[1])
    run_case(updater, support_range=True)
    run_case(updater, support_range=False)
    run_case(updater, support_range=True, omit_content_range=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
