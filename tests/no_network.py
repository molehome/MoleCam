"""Fails if anything that is shipped could reach the network, except the updater.  python no_network.py <folder>"""
import pathlib
import sys

FORBIDDEN = [b"winhttp.dll", b"wininet.dll", b"ws2_32.dll", b"urlmon.dll", b"events.data.microsoft.com"]
bad = 0
for file in sorted(pathlib.Path(sys.argv[1]).rglob("*")):
    if file.suffix.lower() not in (".dll", ".exe"):
        continue
    if file.name == "MoleCamUpdate.exe":  # it looks for new versions, and never sees a picture
        print(f"{file.name}: uses the network, as it should")
        continue
    data = file.read_bytes().lower()
    found = [f.decode() for f in FORBIDDEN if f in data]
    print(f"{file.name}: {', '.join(found) or 'no network code'}")
    bad += bool(found)
sys.exit(bad)
