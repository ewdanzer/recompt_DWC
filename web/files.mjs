// The files the player gives: a ROM (.nds, or a .zip with one in it) and a save.
const MAX_ROM = 512 << 20;  // the largest DS card
export class FileError extends Error {
  constructor(code) {
    super(code);
    this.code = code;  // a key of text.mjs
  }
}

const view = (bytes) => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);

async function inflate(bytes, size) {
  const out = new Uint8Array(size);
  let at = 0;
  const reader = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate-raw")).getReader();
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    if (at + value.length > size) throw new FileError("badZip");
    out.set(value, at);
    at += value.length;
  }
  if (at !== size) throw new FileError("badZip");
  return out;
}

async function fromZip(zip) {
  const v = view(zip);
  let end = zip.length - 22;
  const first = Math.max(0, end - 0xFFFF);
  while (end >= first && v.getUint32(end, true) !== 0x06054B50) end--;
  if (end < first) throw new FileError("badZip");
  let at = v.getUint32(end + 16, true);
  for (let n = v.getUint16(end + 10, true); n > 0; n--) {
    if (at + 46 > zip.length || v.getUint32(at, true) !== 0x02014B50) throw new FileError("badZip");
    const flags = v.getUint16(at + 8, true), method = v.getUint16(at + 10, true);
    const packed = v.getUint32(at + 20, true), size = v.getUint32(at + 24, true);
    const nameSize = v.getUint16(at + 28, true), local = v.getUint32(at + 42, true);
    const name = new TextDecoder().decode(zip.subarray(at + 46, at + 46 + nameSize));
    at += 46 + nameSize + v.getUint16(at + 30, true) + v.getUint16(at + 32, true);
    if (!/\.(nds|srl)$/i.test(name)) continue;
    if ((flags & 1) || (method !== 0 && method !== 8) || size > MAX_ROM) throw new FileError("badZip");
    if (local + 30 > zip.length) throw new FileError("badZip");
    const start = local + 30 + v.getUint16(local + 26, true) + v.getUint16(local + 28, true);
    const data = zip.subarray(start, start + packed);
    if (data.length !== packed) throw new FileError("badZip");
    return method === 0 ? data.slice() : inflate(data, size);
  }
  throw new FileError("noRomInZip");
}

// The ROM in a file, as bytes.
export async function readRom(file) {
  if (file.size > MAX_ROM) throw new FileError("notRom");
  const bytes = new Uint8Array(await file.arrayBuffer());
  const signature = bytes.length < 4 ? 0 : view(bytes).getUint32(0, true);
  if (signature === 0x04034B50) return fromZip(bytes);
  if (signature === 0xAFBC7A37 || signature === 0x21726152) throw new FileError("otherArchive");  // 7z, rar
  if (bytes.length < 0x200) throw new FileError("notRom");
  return bytes;
}

// A save of this game from this page, an emulator or a card reader: the bytes of the card's save chip, or null.
// The same rule as SaveFile's (src/app/save.cpp).
export function readSave(bytes) {
  const FOOTER = "|-DESMUME SAVE-|";  // a .dsv: the chip, then 122 bytes of DeSmuME's
  const text = (from, size) => String.fromCharCode(...bytes.subarray(from, from + size));
  if (bytes.length > 122 && text(bytes.length - FOOTER.length, FOOTER.length) === FOOTER)
    bytes = bytes.subarray(0, bytes.length - 122);
  if (bytes.length < 512 || bytes.length > 1 << 20 || text(0, 8) !== "DIGICHMP") return null;
  return bytes.slice();
}
