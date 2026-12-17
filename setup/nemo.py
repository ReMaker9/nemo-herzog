"""Build the full checkout and activate Nemo for the current Mint user."""

import argparse
import fcntl
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile


SOURCE = Path(__file__).resolve().parents[1]
LOCAL = Path.home() / ".local"
DATA = Path(os.environ.get("XDG_DATA_HOME") or LOCAL / "share")
ROOT = LOCAL / "opt/nemo-herzog"
CURRENT = ROOT / "current"
BACKUP = ROOT / "originals"
LAUNCHER = LOCAL / "bin/nemo"
DESKTOP = DATA / "applications/nemo.desktop"
LINKS = {
    LAUNCHER: "launch-nemo",
    DESKTOP: "share/applications/nemo.desktop",
    DATA / "dbus-1/services/org.Nemo.service": "share/dbus-1/services/nemo.service",
    DATA / "dbus-1/services/org.freedesktop.FileManager1.service":
        "share/dbus-1/services/nemo.FileManager1.service",
}

PACKAGES = """
    build-essential meson ninja-build pkg-config gettext python3-gi
    desktop-file-utils shared-mime-info libgtk-3-bin cinnamon-l10n nemo rsync
    gobject-introspection libgirepository1.0-dev libglib2.0-dev libglib2.0-dev-bin
    libgtk-3-dev libgail-3-dev libcinnamon-desktop-dev libxapp-dev libgsf-1-dev
    libjson-glib-dev libexif-dev libexempi-dev libpolkit-gobject-1-dev
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
""".split()


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def build(prefix):
    with tempfile.TemporaryDirectory(prefix="nemo-build-") as work:
        build_dir = Path(work) / "build"
        run("meson", "setup", build_dir, SOURCE, "--buildtype=release",
            "--prefix", prefix, "--libdir=lib", f"-Dc_link_args=-Wl,-rpath={prefix}/lib")
        run("meson", "compile", "-C", build_dir, "-j", str(min(os.cpu_count() or 1, 8)))
        run("meson", "test", "-C", build_dir, "--no-rebuild", "--print-errorlogs",
            "Typeahead", "Scroll views", "Grouping", "Nemo history", "Text viewers",
            "Programs", "Applications", "Network", "Compare", "Canvas",
            env=dict(os.environ, GSETTINGS_BACKEND="memory"))
        run("meson", "install", "-C", build_dir, "--no-rebuild", "--quiet")

    locale = prefix / "share/locale"
    run(SOURCE / "po/build-local-catalog.sh", locale)
    for catalog in Path("/usr/share/locale").glob("*/LC_MESSAGES/nemo.mo"):
        target = locale / catalog.relative_to("/usr/share/locale")
        if not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            target.symlink_to(catalog)

    # Retain Mint's Nemo defaults without copying unrelated desktop settings.
    schemas = prefix / "share/glib-2.0/schemas"
    override = Path("/usr/share/glib-2.0/schemas/mint-artwork.gschema.override")
    if override.is_file():
        keep = False
        with (schemas / override.name).open("w") as output:
            for line in override.read_text().splitlines():
                if line.startswith("["):
                    keep = line.startswith("[org.nemo.")
                if keep:
                    print(line, file=output)
    run("glib-compile-schemas", "--strict", schemas)

    arch = subprocess.check_output(["dpkg-architecture", "-qDEB_HOST_MULTIARCH"], text=True).strip()
    extensions = Path("/usr/lib") / arch / "nemo/extensions-3.0"
    if extensions.is_dir():
        (prefix / "lib/nemo").mkdir(exist_ok=True)
        (prefix / "lib/nemo/extensions-3.0").symlink_to(extensions)


def prepare_launchers(prefix):
    wrapper = prefix / LINKS[LAUNCHER]
    wrapper.write_text(f"""#!/bin/sh
root={shlex.quote(str(prefix))}
export GSETTINGS_SCHEMA_DIR="$root/share/glib-2.0/schemas"
export GI_TYPELIB_PATH="$root/lib/girepository-1.0${{GI_TYPELIB_PATH:+:$GI_TYPELIB_PATH}}"
exec "$root/bin/nemo" "$@"
""")
    wrapper.chmod(0o755)
    for path, name in LINKS.items():
        if path == LAUNCHER:
            continue
        file = prefix / name
        command = "nemo" if path == DESKTOP else str(prefix / "bin/nemo")
        text = file.read_text()
        if f"Exec={command} " not in text:
            sys.exit(f"Unexpected launcher format in {file}")
        file.write_text(text.replace(f"Exec={command} ", f'Exec="{LAUNCHER}" '))
    run("desktop-file-validate", prefix / LINKS[DESKTOP])
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        run(wrapper, "--version")


def managed(path):
    return path.is_symlink() and path.readlink() == CURRENT / LINKS[path]


def restore_launchers():
    for path in LINKS:
        saved = BACKUP / path.name
        if managed(path):
            path.unlink()
        if os.path.lexists(saved) and not os.path.lexists(path):
            saved.rename(path)


def prune(keep):
    for release in ROOT.glob("release-*"):
        if release not in keep and not release.is_symlink() and (release / ".nemo-herzog").is_file():
            shutil.rmtree(release)


def activate(prefix):
    # During updates all four launchers switch together via one symlink.
    first = not CURRENT.is_symlink()
    BACKUP.mkdir(exist_ok=True)
    try:
        for path, target in LINKS.items():
            if managed(path):
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            if os.path.lexists(path):
                saved = BACKUP / path.name
                if not first or os.path.lexists(saved) or (path.is_dir() and not path.is_symlink()):
                    sys.exit(f"Refusing to overwrite {path}")
                print(f"Saving {path} in {BACKUP}")
                path.rename(saved)
            path.symlink_to(CURRENT / target)
        link = prefix / "activate"
        link.symlink_to(prefix)
        link.replace(CURRENT)
    except BaseException:
        if first:
            restore_launchers()
        raise


def main():
    parser = argparse.ArgumentParser(prog="./mint-setup nemo")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--no-apt", action="store_true")
    mode.add_argument("--remove", action="store_true")
    args = parser.parse_args()
    if os.geteuid() == 0:
        sys.exit("Run ./mint-setup as your desktop user, without sudo.")
    if not DATA.is_absolute() or not LOCAL.is_absolute():
        sys.exit("HOME and XDG_DATA_HOME must be absolute paths.")
    if any(char in str(LOCAL) for char in '"%$`\\\n\r'):
        sys.exit("Unsupported character in the launcher path.")
    ROOT.mkdir(parents=True, exist_ok=True)
    lock = (ROOT / ".lock").open("a")
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    if args.remove:
        for path in LINKS:
            if os.path.lexists(BACKUP / path.name) and os.path.lexists(path) and not managed(path):
                sys.exit(f"Keep {path} or restore its backup in {BACKUP} manually.")
        restore_launchers()
        if CURRENT.is_symlink():
            CURRENT.unlink()
        prune([])
        print("Nemo launchers restored. Settings and APT packages were kept.")
    else:
        if not args.no_apt:
            os.environ["PATH"] = "/usr/bin:/bin:/usr/sbin:/sbin"
            run("sudo", "apt-get", "update")
            run("sudo", "apt-get", "install", "--no-remove", "--no-install-recommends", *PACKAGES)
        previous = CURRENT.resolve()
        prefix = Path(tempfile.mkdtemp(prefix="release-", dir=ROOT))
        try:
            build(prefix)
            prepare_launchers(prefix)
            (prefix / ".nemo-herzog").touch()
            activate(prefix)
        finally:
            if CURRENT.resolve() != prefix.resolve():
                shutil.rmtree(prefix)
        # An open window may still be using the previous version's resources.
        prune([prefix, previous])
        print(f"Nemo installed in {prefix}")
    if DESKTOP.parent.is_dir():
        run("update-desktop-database", DESKTOP.parent)
    print("Log out and back in to switch versions. Open windows have been left alone.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
