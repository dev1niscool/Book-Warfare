// Each asset is an independently compressed, little-endian chunk. Odd vertex counts
// can put the next uint32 at an unaligned offset; copy only those unaligned streams.
export class CampusReader {
  constructor(bytes, signature) {
    this.bytes = bytes;
    this.at = 4;
    if (String.fromCharCode(...bytes.subarray(0, 4)) !== signature)
      throw new Error('Unsupported campus survey.');
  }
  array(Type, length) {
    const begin = this.at;
    const end = begin + length * Type.BYTES_PER_ELEMENT;
    if (!Number.isSafeInteger(length) || length < 0 || end > this.bytes.length)
      throw new Error('Incomplete campus survey.');
    this.at = end;
    const offset = this.bytes.byteOffset + begin;
    if (offset % Type.BYTES_PER_ELEMENT === 0) return new Type(this.bytes.buffer, offset, length);
    return new Type(this.bytes.slice(begin, end).buffer);
  }
  u32() {
    return this.array(Uint32Array, 1)[0];
  }
  i32() {
    return this.array(Int32Array, 1)[0];
  }
  finish() {
    if (this.at !== this.bytes.length) throw new Error('Unexpected campus survey data.');
  }
  deltas(length, Type) {
    const b = this.array(Uint8Array, length * 4);
    const result = new Type(length);
    let value = 0;
    for (let i = 0; i < length; i++) {
      const z = b[i] | (b[i + length] << 8) | (b[i + 2 * length] << 16) | (b[i + 3 * length] << 24);
      value += (z >>> 1) ^ -(z & 1);
      result[i] = value;
    }
    return result;
  }
}

export async function fetchCampusChunk(url, signal, progress) {
  const response = await fetch(url, { signal });
  if (!response.ok) throw new Error('Could not load the campus survey (' + response.status + ').');
  let stream = response.body;
  if (stream && progress && typeof TransformStream === 'function') {
    let loaded = 0;
    stream = stream.pipeThrough(
      new TransformStream({
        transform(chunk, controller) {
          loaded += chunk.byteLength;
          progress(loaded);
          controller.enqueue(chunk);
        },
      })
    );
  }
  if (stream && typeof DecompressionStream === 'function') {
    return new Uint8Array(
      await new Response(stream.pipeThrough(new DecompressionStream('deflate'))).arrayBuffer()
    );
  }
  const packed = new Uint8Array(await (stream ? new Response(stream) : response).arrayBuffer());
  const { unzlibSync } = await import('three/addons/libs/fflate.module.js');
  return unzlibSync(packed);
}
