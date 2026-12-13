"""Package the addon without modifying the game installation."""
from hashlib import sha1
from pathlib import Path
from struct import pack

root = Path(__file__).resolve().parents[1]
src = root / "FieldChess"
dest = root / "@FieldChess" / "Addons" / "FieldChess.pbo"
dest.parent.mkdir(parents=True, exist_ok=True)
entries = sorted(p for p in src.rglob("*") if p.is_file())
head = bytearray(b"\0sreV"+bytes(16)+b"prefix\0FieldChess\0\0")
data = bytearray()
for path in entries:
    payload = path.read_bytes()
    head += str(path.relative_to(src)).replace("/", "\\").encode() + b"\0"
    head += pack("<5I",0,0,0,0,len(payload))
    data += payload
body = head + bytes(21) + data
package = body + b"\0" + sha1(body).digest()
dest.write_bytes(package)
release = root / "builds" / "FieldChess.pbo"
release.parent.mkdir(parents=True, exist_ok=True)
release.write_bytes(package)
print(f"{dest.name}: {len(entries)} files, {dest.stat().st_size} bytes")
