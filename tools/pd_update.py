#!/usr/bin/env python3
# Perfect Dark XBLA PC Recomp - updates for the Linux build (Python 3, standard library only).
#
# The Windows release does this in C++ (src/pd_update.h and the launcher's update window,
# packaging/launcher/update.cpp); this is the same procedure for the Linux release, shipped as
# resources/runtime/pd_update.py (as GoldenEye 007's port does, its ge_update.py):
#
#   pd_update.py check <this version>   prints "latest <version>", "size <bytes>" and one result
#                                       line: "result newer", "result current" or
#                                       "result error <why>". (The game asks GitHub itself, in
#                                       C++; this is for a terminal and for tests.)
#   pd_update.py install <release root> "Perfect Dark.sh --update" (the game's Check for Updates >
#                                       Update now): downloads, checks and installs the latest
#                                       release. Prints "progress <0-100> <text>" lines, then
#                                       "done <version>", "current <version>" or "error <why>";
#                                       exit 0 / 0 / 1.
#   pd_update.py recover <release root> puts back the old version when an install was cut off.
#
# The one source is this project's GitHub releases: the latest release's tag (vX.Y.Z) and its
# asset Perfect-Dark-XBLA-PC-Recomp-vX.Y.Z-linux-x86_64.tar.gz, whose SHA-256 GitHub reports
# with the asset ("digest": "sha256:..."). Without a digest nothing is downloaded. Nothing is
# sent but the requests themselves (User-Agent "PerfectDark-XBLA-PC-Recomp/<version>", as the
# game's). PD_UPDATE_API (environment, for testing; the game reads it too) points at another
# releases URL; plain http is allowed only for 127.0.0.1.
#
# Only the program files are replaced: Perfect Dark.sh, README.txt, recomplauncher.json,
# licenses/ and resources/runtime/ (not runtime/logs). resources/assets (the imported game data),
# resources/userdata (saves, settings, screenshots, caches) and resources/texture-packs are never
# touched; a release holds none of them. Each new file is first written beside its target as
# <name>.update-new, then each target becomes <name>.update-old and the new file takes its name;
# any error puts everything back. resources/.update exists from the start of an install to its
# end, so a cut-off install is found by "recover" at the next start: before the swap finished
# (no resources/.update/committed) it puts every old file back and removes the files the update
# added (resources/.update/added lists them); after it, it only clears the leftovers.
import hashlib
import json
import os
import re
import shutil
import sys
import tarfile
import urllib.error
import urllib.parse
import urllib.request

API = "https://api.github.com/repos/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases/latest"
PREFIX = "Perfect-Dark-XBLA-PC-Recomp-v"
SUFFIX = "-linux-x86_64.tar.gz"
TOP = "Perfect Dark"
SCRIPT = "Perfect Dark.sh"
GAME = "resources/runtime/Perfect Dark"
NEW, OLD = ".update-new", ".update-old"
MAX_DOWNLOAD = 1 << 30


# ------------------------------------------------------------- versions --
def compare_versions(a, b):
    """<0, 0, >0 as src/pd_update.h's CompareVersions: the numbers, then a letter (none < a < b),
    then a pre-release part after '-' (any pre-release is older than none)."""
    def split(v):
        if v[:1] in ("v", "V"):
            v = v[1:]
        pre = ""
        if "-" in v:
            v, pre = v.split("-", 1)
        m = re.match(r"^([0-9.]*)(.*)$", v)
        nums = [int(n) for n in m.group(1).split(".") if n]
        return nums, m.group(2), pre
    na, la, pa = split(a)
    nb, lb, pb = split(b)
    for k in range(max(len(na), len(nb))):
        x = na[k] if k < len(na) else 0
        y = nb[k] if k < len(nb) else 0
        if x != y:
            return -1 if x < y else 1
    if la != lb:
        return -1 if la < lb else 1
    if bool(pa) != bool(pb):
        return 1 if not pa else -1
    if pa != pb:
        return -1 if pa < pb else 1
    return 0


# ----------------------------------------------------------------- HTTP --
def allowed(url):
    u = urllib.parse.urlsplit(url)
    return u.scheme == "https" or (u.scheme == "http" and u.hostname == "127.0.0.1")


class SafeRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not allowed(newurl):
            raise urllib.error.URLError("refused a redirect to " + newurl)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


OPENER = urllib.request.build_opener(SafeRedirect)


def open_url(url, version, accept):
    if not allowed(url):
        raise RuntimeError("only https addresses are used")
    req = urllib.request.Request(url, headers={"User-Agent": "PerfectDark-XBLA-PC-Recomp/" + version,
                                               "Accept": accept})
    return OPENER.open(req, timeout=30)


def latest_release(version):
    """(version, url, size, sha256) of the latest release; url / sha256 are None when missing."""
    api = os.environ.get("PD_UPDATE_API") or API
    try:
        with open_url(api, version, "application/vnd.github+json") as r:
            root = json.loads(r.read(8 << 20).decode("utf-8"))
    except urllib.error.HTTPError as e:
        if e.code in (403, 429):
            raise RuntimeError("GitHub is busy (too many checks); try again in an hour")
        raise RuntimeError("GitHub answered %d" % e.code)
    except Exception as e:  # no network, GitHub down...
        raise RuntimeError("GitHub could not be reached (%s)" % getattr(e, "reason", e))
    tag = str(root.get("tag_name") or "")
    latest = tag[1:] if tag[:1] in ("v", "V") else tag
    if not latest:
        raise RuntimeError("the latest release has no version")
    if not re.fullmatch(r"[0-9A-Za-z._-]+", latest):
        raise RuntimeError("the latest release's version could not be read")
    want = PREFIX + latest + SUFFIX
    url = size = sha = None
    for a in root.get("assets") or []:
        if a.get("name") != want:
            continue
        url = a.get("browser_download_url")
        size = a.get("size")
        digest = str(a.get("digest") or "").lower()
        if digest.startswith("sha256:") and re.fullmatch(r"[0-9a-f]{64}", digest[7:]):
            sha = digest[7:]
    return latest, url, size if isinstance(size, int) else 0, sha


# ---------------------------------------------------------------- check --
def check(current):
    try:
        latest, url, size, sha = latest_release(current)
    except RuntimeError as e:
        print("result error %s" % e)
        return 0
    print("latest %s" % latest)
    print("size %d" % size)
    if compare_versions(latest, current) <= 0:
        print("result current")
    elif not url:
        print("result error release v%s has no Linux download" % latest)
    elif not sha:
        print("result error release v%s has no checksum, so its download could not be checked" % latest)
    else:
        print("result newer")
    return 0


# -------------------------------------------------------------- install --
def progress(pct, text):
    print("progress %d %s" % (pct, text), flush=True)


def program_file(rel):
    """Whether a release-relative path is a program file an update replaces."""
    parts = rel.split("/")
    if len(parts) == 1:
        return parts[0] in (SCRIPT, "README.txt", "recomplauncher.json")
    if parts[0] == "licenses":
        return True
    if len(parts) >= 3 and parts[0] == "resources" and parts[1] == "runtime":
        return parts[2] != "logs"
    return False


def unpack(archive, dest):
    """Unpacks the release's regular files below dest; refuses anything else. Returns rel paths."""
    files = []
    with tarfile.open(archive, "r:gz") as tar:
        for m in tar:
            name = m.name
            if name.startswith("./"):
                name = name[2:]
            parts = name.rstrip("/").split("/")
            if (not name or name.startswith("/") or "\\" in name or any(p in ("", ".", "..") for p in parts)
                    or parts[0] != TOP):
                raise RuntimeError("the download holds an unexpected path (%s)" % m.name)
            if m.isdir():
                continue
            if not m.isfile():
                raise RuntimeError("the download holds a link or device (%s)" % m.name)
            rel = "/".join(parts[1:])
            if not rel:
                continue
            if rel.endswith(NEW) or rel.endswith(OLD):
                raise RuntimeError("the download holds an unexpected name (%s)" % m.name)
            target = os.path.join(dest, rel)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            src = tar.extractfile(m)
            with open(target, "wb") as out:
                shutil.copyfileobj(src, out)
            os.chmod(target, 0o755 if m.mode & 0o111 else 0o644)
            files.append(rel)
    return files


def write_text(path, text):
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
        f.flush()
        os.fsync(f.fileno())


def install(root):
    root = os.path.abspath(root)
    res = os.path.join(root, "resources")
    runtime = os.path.join(res, "runtime")
    work = os.path.join(res, ".update")
    try:
        with open(os.path.join(runtime, "version.txt")) as f:
            current = f.read().strip()
    except OSError:
        print("error this folder is not a Perfect Dark release (resources/runtime/version.txt is missing)")
        return 1
    if os.path.isdir(work):  # a cut-off install not yet put back
        recover(root)
    progress(2, "Asking GitHub for the latest release")
    try:
        latest, url, size, sha = latest_release(current)
    except RuntimeError as e:
        print("error %s" % e)
        return 1
    if compare_versions(latest, current) <= 0:
        print("current %s" % current)
        return 0
    if not url:
        print("error release v%s has no Linux download" % latest)
        return 1
    if not sha:
        print("error release v%s has no checksum, so its download could not be checked" % latest)
        return 1
    if not allowed(url):
        print("error the download address is not https")
        return 1

    os.makedirs(work)
    archive = os.path.join(work, PREFIX + latest + SUFFIX)
    try:
        # 1. Download, hashing as it comes.
        h = hashlib.sha256()
        got = 0
        with open_url(url, current, "application/octet-stream") as r, open(archive, "wb") as out:
            total = int(r.headers.get("Content-Length") or size or 0)
            last = -1
            while True:
                chunk = r.read(1 << 16)
                if not chunk:
                    break
                got += len(chunk)
                if got > MAX_DOWNLOAD:
                    raise RuntimeError("the download is far larger than a release")
                h.update(chunk)
                out.write(chunk)
                pct = 5 + (70 * got // total if total else 0)
                if pct != last:
                    progress(min(pct, 75), "Downloading v%s (%d of %d MB)" % (latest, got >> 20, total >> 20))
                    last = pct
        if total and got != total:
            raise RuntimeError("the download was cut off; nothing was changed")
        progress(76, "Checking the download")
        if h.hexdigest() != sha:
            raise RuntimeError("the download does not match GitHub's checksum; nothing was changed")
        # 2. Unpack it and check it is a Perfect Dark release of that version.
        progress(80, "Unpacking")
        release = os.path.join(work, "release")
        files = unpack(archive, release)
        try:
            with open(os.path.join(release, "resources", "runtime", "version.txt")) as f:
                if f.read().strip() != latest:
                    raise RuntimeError("the download is not release v%s" % latest)
        except OSError:
            raise RuntimeError("the download is not a Perfect Dark release")
        for need in (SCRIPT, GAME):
            if need not in files:
                raise RuntimeError("the download is not a Perfect Dark release (%s is missing)" % need)
        files = [f for f in files if program_file(f)]
        # 3. Every new file beside its target.
        progress(90, "Installing")
        staged = []
        rel = ""
        try:
            for rel in files:
                target = os.path.join(root, rel)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                shutil.copy2(os.path.join(release, rel), target + NEW)
                staged.append(target + NEW)
        except OSError as e:
            for s in staged:
                try:
                    os.remove(s)
                except OSError:
                    pass
            raise RuntimeError("could not write %s (%s); nothing was changed" % (rel, e.strerror))
        # The files that are new to this folder, for "recover" (written before any swap).
        added = [rel for rel in files if not os.path.lexists(os.path.join(root, rel))]
        write_text(os.path.join(work, "added"), "".join(r + "\n" for r in added))
        # 4. Swap them in; undo everything on a failure.
        done = []
        try:
            for rel in files:
                target = os.path.join(root, rel)
                had_old = os.path.lexists(target)
                if had_old:
                    os.replace(target, target + OLD)
                try:
                    os.replace(target + NEW, target)
                except OSError:
                    if had_old:
                        os.replace(target + OLD, target)
                    raise
                done.append((target, had_old))
        except OSError as e:
            for target, had_old in reversed(done):
                try:
                    if had_old:
                        os.replace(target + OLD, target)
                    else:
                        os.remove(target)
                except OSError:
                    pass
            for s in staged:
                try:
                    os.remove(s)
                except OSError:
                    pass
            raise RuntimeError("could not replace %s (%s); nothing was changed" % (rel, e.strerror))
        # From here a cut-off install is finished, not undone.
        write_text(os.path.join(work, "committed"), latest + "\n")
        # 5. The old files go.
        for target, had_old in done:
            if had_old:
                try:
                    os.remove(target + OLD)
                except OSError:
                    pass
    except RuntimeError as e:
        shutil.rmtree(work, ignore_errors=True)
        print("error %s" % e)
        return 1
    except Exception as e:  # the network cut off mid-download, disk full...
        shutil.rmtree(work, ignore_errors=True)
        print("error %s" % (getattr(e, "reason", None) or e))
        return 1
    shutil.rmtree(work, ignore_errors=True)
    progress(100, "Updated to v%s" % latest)
    print("done %s" % latest)
    return 0


def recover(root):
    """After a cut-off install (resources/.update still there): before its swap was committed, every
    *.update-old goes back over its file and the files the update added go; after it, only the
    *.update-old leftovers go. *.update-new files always go."""
    root = os.path.abspath(root)
    work = os.path.join(root, "resources", ".update")
    if not os.path.isdir(work):
        return 0
    committed = os.path.isfile(os.path.join(work, "committed"))
    added = []
    try:
        with open(os.path.join(work, "added"), encoding="utf-8") as f:
            added = [line.rstrip("\n") for line in f if line.strip()]
    except OSError:
        pass  # cut off before any swap: nothing was added
    restored = 0
    places = [root, os.path.join(root, "licenses"), os.path.join(root, "resources", "runtime")]
    for place in places:
        if not os.path.isdir(place):
            continue
        walk = os.walk(place) if place != root else [(root, [], os.listdir(root))]
        for folder, _, names in walk:
            for n in names:
                p = os.path.join(folder, n)
                try:
                    if n.endswith(NEW):
                        os.remove(p)
                    elif n.endswith(OLD):
                        if committed:
                            os.remove(p)
                        else:
                            os.replace(p, p[: -len(OLD)])
                            restored += 1
                except OSError:
                    pass
    if not committed:
        for rel in added:
            if program_file(rel):
                try:
                    os.remove(os.path.join(root, rel))
                except OSError:
                    pass
        if restored or added:
            print("an update was cut off: put the previous version back (%d files)" % restored)
    else:
        print("an update was cut off after installing: cleared its leftovers")
    shutil.rmtree(work, ignore_errors=True)
    return 0


def main(argv):
    if len(argv) == 3 and argv[1] == "check":
        return check(argv[2])
    if len(argv) == 3 and argv[1] == "install":
        return install(argv[2])
    if len(argv) == 3 and argv[1] == "recover":
        return recover(argv[2])
    print("usage: pd_update.py check <version> | install <release root> | recover <release root>",
          file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
