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
    content_disposition = ""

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
            if self.content_disposition:
                self.send_header("Content-Disposition", self.content_disposition)
            self.end_headers()
            self.wfile.write(body)
            return

        self.send_response(200)
        self.send_header("Content-Length", str(len(self.payload)))
        if self.content_disposition:
            self.send_header("Content-Disposition", self.content_disposition)
        self.end_headers()
        self.wfile.write(self.payload)

    def log_message(self, format, *args):
        return


def run_server(payload, support_range, omit_content_range=False, content_disposition=""):
    handler = type("Handler", (RangeHandler,), {})
    handler.payload = payload
    handler.support_range = support_range
    handler.omit_content_range = omit_content_range
    handler.content_disposition = content_disposition
    server = socketserver.ThreadingTCPServer(("127.0.0.1", 0), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server


def run_case(
    updater,
    support_range,
    omit_content_range=False,
    use_md5=False,
    bad_md5=False,
    use_sha256=True,
    bad_sha256=False,
    target_exists=True,
    content_disposition='attachment; filename="HeaderApp.exe"',
    expected_target_name=None,
):
    payload = (b"0123456789abcdef" * 320 * 1024) + b"tail"
    server = run_server(payload, support_range, omit_content_range, content_disposition)
    try:
        with tempfile.TemporaryDirectory() as temp_dir:
            temp_path = pathlib.Path(temp_dir)
            old_target = temp_path / "target.exe"
            expected_target = temp_path / (expected_target_name or "HeaderApp.exe")
            launched = temp_path / "launched.txt"
            launcher = temp_path / "launcher.cmd"
            if target_exists:
                old_target.write_bytes(b"old")
            launcher.write_text(f"@echo off\r\necho launched>\"{launched}\"\r\n", encoding="ascii")

            sha256 = hashlib.sha256(payload).hexdigest()
            md5 = hashlib.md5(payload).hexdigest()
            url = f"http://127.0.0.1:{server.server_address[1]}/payload.bin"
            command = [
                str(updater),
                "--url",
                url,
                "--target",
                str(old_target),
                "--launch",
                str(launcher),
                "--timeout",
                "30",
            ]
            if use_sha256:
                command.extend(["--sha256", "0" * 64 if bad_sha256 else sha256])
            if use_md5:
                command.extend(["--md5", "0" * 32 if bad_md5 else md5])
            env = os.environ.copy()
            env["UPDATER_TEST_NO_UI"] = "1"
            result = subprocess.run(
                command,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                env=env,
                timeout=60,
            )
            if bad_md5 or bad_sha256:
                if result.returncode != 30:
                    raise AssertionError(f"bad hash returned {result.returncode}")
                if target_exists and old_target.exists() and old_target.read_bytes() != b"old":
                    raise AssertionError("target changed after bad hash")
                if expected_target.exists():
                    raise AssertionError("target created after bad hash")
                return
            if result.returncode != 0:
                raise AssertionError(f"updater returned {result.returncode}")
            if not expected_target.exists():
                raise AssertionError(f"expected target was not created: {expected_target}")
            if expected_target.read_bytes() != payload:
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
    run_case(updater, support_range=True, use_md5=True, use_sha256=False)
    run_case(updater, support_range=True, use_md5=True)
    run_case(updater, support_range=True, target_exists=False)
    run_case(
        updater,
        support_range=True,
        target_exists=False,
        content_disposition="attachment; filename*=UTF-8''%E7%BB%BF%E6%B3%A1%E6%B3%A166%E5%8D%95_v1.0.68.exe",
        expected_target_name="绿泡泡66单_v1.0.68.exe",
    )
    run_case(updater, support_range=False, use_md5=True, bad_md5=True, use_sha256=False)
    run_case(updater, support_range=True, use_md5=True, bad_md5=True)
    run_case(updater, support_range=True, use_md5=True, bad_sha256=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
