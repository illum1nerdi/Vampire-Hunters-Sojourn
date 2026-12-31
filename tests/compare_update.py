"""Updates a packed game from a stand-in for GitHub on this PC, in every way that can go well or
wrong, and compares what is left with the packages. Nothing is asked of GitHub.

usage: compare_update.py OLD NEW ROM [NAME]
OLD and NEW are packages, both .zip for Windows or both .AppImage for Linux, configured with
  -DGAME_VERSION=0.90 (0.91 for NEW) -DUPDATE_SOURCE=http://127.0.0.1:8791/latest.json
With NAME, only that test runs. The game is hidden and mute in all of them."""
import hashlib, io, json, os, shutil, subprocess, sys, tempfile, threading, time, zipfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT, WINDOWS = 8791, os.name == "nt"
WORK = "VampireHuntersSojourn-update"
END = "-Windows-x64.zip" if WINDOWS else "-Linux-x64.AppImage"


class Server(ThreadingHTTPServer):
    daemon_threads = True
    answer, data, cut, slow, asked, got = None, b"", None, 0, 0, 0


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        s = self.server
        if self.path == "/latest.json":
            s.asked += 1
            if s.answer == "hang":
                time.sleep(60)
                return
            self.reply(s.answer if isinstance(s.answer, bytes) else json.dumps(s.answer).encode())
        elif self.path == "/moved":  # as GitHub does for downloads
            self.send_response(302)
            self.send_header("Location", f"http://127.0.0.1:{PORT}/file")
            self.end_headers()
        elif self.path == "/file":
            s.got += 1
            self.reply(s.data, s.cut)
        else:
            self.send_error(404)

    def reply(self, data, cut=None):
        self.send_response(200)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        data = data[:cut]
        try:
            for i in range(0, len(data), 65536):
                self.wfile.write(data[i:i + 65536])
                if self.server.slow:
                    time.sleep(self.server.slow)
        except OSError:
            pass


def answer(data, version="v0.91", **change):
    file = {"name": "VampireHuntersSojourn" + END, "state": "uploaded", "size": len(data), "digest": "sha256:" + hashlib.sha256(data).hexdigest(),
            "browser_download_url": f"http://127.0.0.1:{PORT}/moved"}
    return {"tag_name": version, "assets": [{**file, "name": "Other.apk"}, {**file, **change}]}


def repack(data, change):
    """The zip again, with its files put through a function."""
    files = {i.filename: zipfile.ZipFile(io.BytesIO(data)).read(i) for i in zipfile.ZipFile(io.BytesIO(data)).infolist()}
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, content in change(files).items():
            z.writestr(name, content)
    return out.getvalue()


class Place:
    """The old version, installed in a folder of its own with things of the player's beside it."""

    def __init__(self, package, rom):
        # A folder with a space and letters beyond ASCII.
        self.top = os.path.realpath(tempfile.mkdtemp(prefix="update-"))
        self.folder = os.path.join(self.top, "Spiele \u00fc \u5854")
        self.data = os.path.join(self.top, "data")
        os.makedirs(self.folder), os.makedirs(self.data)
        if WINDOWS:
            zipfile.ZipFile(package).extractall(self.folder)
            self.program = os.path.join(self.folder, "My Hunter.exe")
            os.rename(os.path.join(self.folder, "VampireHuntersSojourn.exe"), self.program)
        else:
            self.program = os.path.join(self.folder, "My Hunter.AppImage")
            shutil.copy(package, self.program)
            os.chmod(self.program, 0o755)
        self.rom = rom
        for path, text in ((os.path.join(self.folder, "notes.txt"), b"mine"), (os.path.join(self.data, "save1.dat"), b"not a save, but his"), (os.path.join(self.data, "options.txt"), b"crt=off\n")):
            with open(path, "wb") as f:
                f.write(text)

    def files(self):
        out = {}
        for top in (self.folder, self.data):
            for base, _, names in os.walk(top):
                for n in names:
                    path = os.path.join(base, n)
                    with open(path, "rb") as f:
                        out[os.path.relpath(path, self.top)] = hashlib.sha256(f.read()).hexdigest()
        return out

    def start(self, says="yes", **env):
        if WINDOWS:  # no library of a compiler's by accident
            env["PATH"] = os.environ["SystemRoot"] + "\\System32"
        env = {**os.environ, "RECOMPLAUNCHER_DATA": self.data, "UPDATE_ANSWER": says, **env}
        self.log = open(os.path.join(self.top, "log.txt"), "wb")
        return subprocess.Popen([self.program, "--mute", "--hidden", "--no-crt", self.rom], env=env, stdout=self.log, stderr=self.log, cwd=self.top)

    def running(self, everything=False):
        """The games of this copy, whoever started them."""
        if WINDOWS:
            script = "Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -and $_.ExecutablePath.StartsWith($env:PLACE) } | ForEach-Object { [string]$_.ProcessId + ' ' + $_.CommandLine }"
            out = subprocess.run(["powershell", "-NoProfile", "-Command", script], env={**os.environ, "PLACE": self.top.replace("/", "\\")}, capture_output=True, text=True, errors="replace").stdout
            return [(int(l.split()[0]), l.split(" ", 1)[1]) for l in out.splitlines() if l.strip()]
        found = []
        for pid in filter(str.isdigit, os.listdir("/proc")):
            try:
                with open(f"/proc/{pid}/environ", "rb") as f:
                    mine = self.data.encode() in f.read()
                with open(f"/proc/{pid}/cmdline", "rb") as f:
                    line = f.read().replace(b"\0", b" ").decode(errors="replace")
                # An AppImage has another process that holds its files, and ends by itself.
                if mine and (everything or os.readlink(f"/proc/{pid}/exe").endswith("/VampireHuntersSojourn")):
                    found.append((int(pid), line))
            except OSError:
                pass
        return found

    def stop(self):
        for pid, _ in self.running():
            if WINDOWS:
                subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)
            else:
                try:
                    os.kill(pid, 9)
                except OSError:
                    pass
        time.sleep(0.5)
        self.log.close()
        check(until(lambda: not self.running(True), 20), f"no process stays behind: {self.running(True)}")

    def close(self):
        self.stop()
        shutil.rmtree(self.top, ignore_errors=True)


problems = 0


def check(ok, what):
    global problems
    if not ok:
        problems += 1
        print("  FAIL", what)


def until(what, seconds=40):
    end = time.time() + seconds
    while time.time() < end:
        if what():
            return True
        time.sleep(0.1)
    return False


def main():
    old_path, new_path, rom = map(os.path.abspath, sys.argv[1:4])
    only = sys.argv[4] if len(sys.argv) > 4 else None
    with open(new_path, "rb") as f:
        new = f.read()
    server = Server(("127.0.0.1", PORT), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()

    def wanted():
        """What the folder should hold afterwards."""
        if not WINDOWS:
            return {"My Hunter.AppImage": hashlib.sha256(new).hexdigest()}
        z = zipfile.ZipFile(io.BytesIO(new))
        return {"My Hunter.exe" if n == "VampireHuntersSojourn.exe" else n: hashlib.sha256(z.read(n)).hexdigest() for n in z.namelist()}

    def begin(name, **server_as):
        if only and only != name:
            return None
        print(name)
        server.answer, server.data, server.cut, server.slow, server.asked, server.got = answer(new), new, None, 0, 0, 0
        for k, v in server_as.items():
            setattr(server, k, v)
        return Place(old_path, rom)

    def good(name, **server_as):
        p = begin(name, **server_as)
        if not p:
            return
        before = p.files()
        p.start()
        check(until(lambda: server.asked == 2), "the new version starts and looks for updates itself")
        check(until(lambda: not os.path.exists(os.path.join(p.folder, WORK)) and not os.path.exists(p.program + ".new"), 15), "nothing is left lying about")
        after, folder = p.files(), os.path.basename(p.folder)
        for n, h in wanted().items():
            check(after.get(os.path.join(folder, n)) == h, f"{n} is the new one")
            before.pop(os.path.join(folder, n), None), after.pop(os.path.join(folder, n), None)
        check(before == after, "the player's files are as they were")
        alive = p.running()
        check(len(alive) == 1 and "--hidden" in alive[0][1] and os.path.basename(rom) in alive[0][1], f"one game runs, with the same options: {alive}")
        p.close()

    def nothing(name, seconds=9, env={}, says="yes", asked=1, hold=None, **server_as):
        p = begin(name, **server_as)
        if not p:
            return
        before, held = p.files(), hold(p) if hold else None
        game = p.start(says, **env)
        time.sleep(seconds)
        check(game.poll() is None and len(p.running()) == 1, "the old version still runs")
        check(server.asked == asked, f"it asked {server.asked} times")
        if held:
            held.close()
        p.stop()
        with open(os.path.join(p.top, "log.txt"), "rb") as f:
            text = f.read().decode(errors="replace")
        print("   ", " | ".join(l for l in text.splitlines() if "update" in l.lower()) or "(says nothing)")
        after = p.files()
        check(before == after, f"nothing changed: {set(before.items()) ^ set(after.items())}")
        p.close()

    good("good")
    good("slow", slow=0.05)
    nothing("no", says="no")
    nothing("same version", answer=answer(new, "v0.90"))
    nothing("older version", answer=answer(new, "v0.1.1"))
    nothing("another sum", answer=answer(new, digest="sha256:" + "0" * 64))
    nothing("another size", answer=answer(new, size=len(new) - 1))
    nothing("no sum", answer=answer(new, digest=None))
    nothing("cut off", cut=len(new) // 2)
    nothing("no such file", answer=answer(new, browser_download_url=f"http://127.0.0.1:{PORT}/none"))
    nothing("nonsense", answer=b"<html>Sign in</html>")
    nothing("no answer", answer="hang")
    nothing("RecompLauncher", asked=0, env={"RECOMPLAUNCHER": "1"})
    if WINDOWS:
        bad = {
            "a program that can't run": lambda f: {**f, "VampireHuntersSojourn.exe": b"MZ" + bytes(5000)},
            "a missing library": lambda f: {k: v for k, v in f.items() if k != "SDL3.dll"},
            "no program": lambda f: {k: v for k, v in f.items() if k != "VampireHuntersSojourn.exe"},
            "a file that climbs out": lambda f: {**f, "../evil.txt": b"x"},
            "a file in a folder": lambda f: {**f, "sub/evil.txt": b"x"},
        }
        for name, change in bad.items():
            data = repack(new, change)
            nothing(name, data=data, answer=answer(data))
        nothing("another version inside", answer=answer(new, "v0.92"))

        def lock(p):  # open, and not shared for moving
            return open(os.path.join(p.folder, "README.md"), "rb")
        nothing("a file in use", hold=lock)
    else:
        for name, data in {"a program that can't run": new[:1000] + bytes(5000), "not a program": b"hello\n" * 1000}.items():
            nothing(name, data=data, answer=answer(data))
        nothing("another version inside", answer=answer(new, "v0.92"))

        class Lock:
            def __init__(self, p):
                self.folder = p.folder
                os.chmod(p.folder, 0o555)

            def close(self):
                os.chmod(self.folder, 0o755)
        nothing("a folder he can't write in", hold=Lock)
    server.shutdown(), server.server_close()
    nothing("no internet", asked=0)
    print(problems, "problems")
    return problems > 0


sys.exit(main())
