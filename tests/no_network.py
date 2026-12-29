"""Fails if anything that is shipped could reach the network, except the updater.  python no_network.py <folder>

There is no firewall rule behind this: it is what keeps the promise. So it lists what is allowed, and anything new fails until somebody has
looked at it. tests/webcam.ps1 also has Windows report every connection while the app is used.
"""
import pathlib
import re
import struct
import sys

# The parts of Windows that may be used. None of them is for the network.
LIBRARIES = set("""advapi32 comctl32 comdlg32 dbghelp dxgi gdi32 kernel32 mf mfplat mfreadwrite mfsensorgroup ole32 setupapi shell32 user32 windowscodecs winmm
    onnxruntime msvcp140 msvcp140_1 vcruntime140 vcruntime140_1""".split())
FAMILIES = re.compile(r"api-ms-win-(core|crt|eventing|security)-")
# Some of those can also open a web address, or a program that does. So in our own programs, only these of their functions are allowed.
FUNCTIONS = {
    # Windows' file window can reach places on a network, so MoleCam shows it only in a second process that has no camera: see app/picture.h.
    "comdlg32": {"GetOpenFileNameW"},
    "windowscodecs": {"WICCreateImagingFactory_Proxy"},  # reads pictures, and makes nothing else
    "mf": {"MFEnumDeviceSources"},
    "mfreadwrite": {"MFCreateSourceReaderFromMediaSource"},
    "mfplat": {"MFStartup", "MFShutdown", "MFCreateMediaType", "MFCreateAttributes", "MFCreateVideoSampleAllocatorEx", "MFCreateEventQueue",
               "MFGetSystemTime", "MFCreateStreamDescriptor", "MFCreatePresentationDescriptor"},
    "shell32": {"Shell_NotifyIconW", "CommandLineToArgvW", "SHGetKnownFolderPath"},
    "ole32": {"CoTaskMemFree", "CoTaskMemAlloc", "CoInitializeEx", "CoUninitialize"},
}
# Names that a program could use to load the network, or something that has it, while it runs. The last three are how ONNX Runtime's own reports to
# Microsoft show: where they go, and what it calls its number for the computer. Its files for Linux have them, and those for Windows did not when this was written.
NAMES = """winhttp wininet ws2_32 wsock32 mswsock urlmon dnsapi iphlpapi webservices websocket msxml xmlhttp rasapi32 \\device\\afd
    curl.exe powershell cmd.exe bitsadmin certutil mshta rundll32 events.data.microsoft.com onecollector""".split() + ["telemetry device id"]
OURS = {"molecam.exe", "molecamsource.dll"}
OUTSIDE = ("msvcp", "vcruntime", "concrt", "onnxruntime")  # the start of their names
UPDATER = "molecamupdate.exe"  # it looks for new versions, and never sees a picture
HOME = "https://github.com/molehome/MoleCam/releases/"


def imports(data):
    """{library: {functions}}, from the tables that Windows itself reads: what is loaded at the start, and what is loaded when first used."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0" or struct.unpack_from("<H", data, pe + 24)[0] != 0x20B:
        raise ValueError("not a 64-bit Windows program")
    count, size = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    parts = [struct.unpack_from("<IIII", data, pe + 24 + size + 40 * i + 8) for i in range(count)]

    def at(rva):
        for length, start, raw, offset in parts:
            if start <= rva < start + max(length, raw):
                return rva - start + offset
        raise ValueError("points outside the file")

    def text(rva):
        start = at(rva)
        return data[start:data.index(b"\0", start)].decode("ascii")

    found = {}
    for table, step, name, names in ((1, 20, 12, 0), (13, 32, 4, 16)):
        rva = struct.unpack_from("<I", data, pe + 24 + 112 + 8 * table)[0]
        place = at(rva) if rva else 0
        while rva and struct.unpack_from("<I", data, place + name)[0]:
            library = found.setdefault(text(struct.unpack_from("<I", data, place + name)[0]).lower().removesuffix(".dll"), set())
            entry = at(struct.unpack_from("<I", data, place + names)[0] or struct.unpack_from("<I", data, place + 16)[0])
            while value := struct.unpack_from("<Q", data, entry)[0]:
                library.add(f"#{value & 0xFFFF}" if value >> 63 else text((value & 0x7FFFFFFF) + 2))
                entry += 8
            place += step
    if "kernel32" not in found and not any(FAMILIES.match(n) for n in found):
        raise ValueError("its list of what it uses could not be read")
    return found


def problems(file):
    data, name, wrong = file.read_bytes(), file.name.lower(), []
    # Text is stored in one byte a letter or in two
    plain, wide = data.decode("latin-1"), "\n".join(data[i:].decode("utf-16-le", "replace") for i in (0, 1))
    addresses = set(re.findall(r"(?i)\b(?:https?|wss?|ftp|rtsp)://[\x21-\x7e]*", plain + "\n" + wide))
    used = imports(data)
    if name == UPDATER:
        return [f"an address that is not ours: {a}" for a in addresses if not a.startswith((HOME, "http://schemas.microsoft.com/"))]
    for library, functions in used.items():
        if library not in LIBRARIES and not FAMILIES.match(library):
            wrong.append(f"uses {library}, which is not on the list")
        elif name in OURS:
            wrong += [f"uses {library}!{f}, which is not on the list" for f in sorted(functions - FUNCTIONS.get(library, functions))]
    both = (plain + "\n" + wide).lower()
    wrong += [f"mentions {n}" for n in NAMES if n in both]
    if name in OURS:
        wrong += [f"has the address {a}" for a in addresses if not a.startswith("http://schemas.microsoft.com/")]
        # The only programs it may start
        wrong += [f"mentions {p}" for p in set(re.findall(r"[\w-]+\.exe", both)) if not p.startswith("molecam")]
    return wrong


def main(folder):
    files = [f for f in sorted(pathlib.Path(folder).rglob("*")) if f.suffix.lower() in (".dll", ".exe")]
    missing = (OURS | {UPDATER}) - {f.name.lower() for f in files}
    bad = len(missing)
    for name in missing:
        print(f"{name}: MISSING, so it was not checked")
    here = {f.name.lower() for f in files}
    for file in files:
        try:
            wrong = problems(file)
            # Those that do not come with Windows must come with MoleCam
            wrong += [f"needs {n}.dll, which is not here" for n in sorted(imports(file.read_bytes())) if n.startswith(OUTSIDE) and f"{n}.dll" not in here]
        except (ValueError, struct.error) as e:
            wrong = [f"could not be checked: {e}"]
        good = "goes to our releases on GitHub, and nowhere else" if file.name.lower() == UPDATER else "no way to the network"
        print(f"{file.name}: {'; '.join(wrong) or good}")
        bad += bool(wrong)
    # A check that finds nothing proves little unless it can find something: under another name, the updater must fail.
    updater = next((f for f in files if f.name.lower() == UPDATER), None)
    if updater:
        class Disguised:
            name = "MoleCam.exe"
            read_bytes = staticmethod(updater.read_bytes)
        if not any("winhttp" in w for w in problems(Disguised)):
            print("THE CHECK IS BROKEN: it does not see that the updater uses the network")
            bad += 1
    return bad


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]) and 1)
