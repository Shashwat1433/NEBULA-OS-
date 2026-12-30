import pathlib
import struct
import sys

MAGIC = 0x3152494E
VERSION = 1
NAME_SIZE = 48
HEADER = struct.Struct("<IIII")
ENTRY = struct.Struct("<48sII")

def main():
    if len(sys.argv) != 3:
        print("Usage: mkinitrd.py <output.img> <input_directory>")
        return 1

    output = pathlib.Path(sys.argv[1])
    source = pathlib.Path(sys.argv[2])

    if not source.is_dir():
        print("Error: input directory does not exist")
        return 1

    files = sorted(p for p in source.iterdir() if p.is_file())

    if len(files) > 64:
        print("Error: maximum 64 files allowed")
        return 1

    names = []
    for path in files:
        name = path.name.encode("utf-8")
        if not name or len(name) >= NAME_SIZE:
            print(f"Error: invalid filename: {path.name}")
            return 1
        if name in names:
            print(f"Error: duplicate filename: {path.name}")
            return 1
        names.append(name)

    directory_offset = HEADER.size
    data_offset = directory_offset + len(files) * ENTRY.size

    entries = []
    payload = bytearray()

    for path, name in zip(files, names):
        content = path.read_bytes()
        entries.append(ENTRY.pack(
            name.ljust(NAME_SIZE, b"\0"),
            data_offset + len(payload),
            len(content)
        ))
        payload.extend(content)

    archive = bytearray()
    archive.extend(HEADER.pack(
        MAGIC, VERSION, len(files), directory_offset
    ))

    for entry in entries:
        archive.extend(entry)

    archive.extend(payload)

    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(archive)

    print(f"Created: {output}")
    print(f"Files: {len(files)}")
    print(f"Size: {len(archive)} bytes")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
