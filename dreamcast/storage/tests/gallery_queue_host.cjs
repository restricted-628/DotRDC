/* 32-bit host execution of the game queue and KOS bridge. Keep original
 * sector bytes in transient process memory. */
const assert = require("node:assert/strict");
const fs = require("node:fs");

const [wasm, iso, lba, model, native] = process.argv.slice(2);
const sector = 2048;
const fileBytes = model ? Number(model) : 16054272;
const fd = fs.openSync(iso, "r");
let memory;
let compares = 0;
function string(address) {
    const bytes = Buffer.from(memory.buffer);
    const end = bytes.indexOf(0, address);
    assert(end >= address);
    return bytes.subarray(address, end);
}
function span(address, bytes) {
    return Buffer.from(memory.buffer, address >>> 0, bytes);
}
try {
    const module = new WebAssembly.Module(fs.readFileSync(wasm));
    const imports = {
        memset(address, value, bytes) {
            span(address, bytes).fill(value);
            return address;
        },
        memcpy(destination, source, bytes) {
            span(source, bytes).copy(span(destination, bytes));
            return destination;
        },
        memcmp(a, b, bytes) { return span(a, bytes).compare(span(b, bytes)); },
        strcmp(a, b) { return string(a).compare(string(b)); },
        strncmp(a, b, bytes) {
            return string(a).subarray(0, bytes).compare(string(b).subarray(0, bytes));
        },
        strlen(address) { return string(address).length; },
        strcpy(destination, source) {
            const value = string(source);
            const target = span(destination, value.length + 1);
            value.copy(target);
            target[value.length] = 0;
            return destination;
        },
        strrchr(address, character) {
            const value = string(address);
            if (!character) return address + value.length;
            const at = value.lastIndexOf(character);
            return at < 0 ? 0 : address + at;
        },
        test_failure(line) {
            const source = line >= 1000 ? `transport:${line - 1000}` : `consumer:${line}`;
            throw new Error(`Storage fixture assertion at ${source}`);
        },
        test_original_read(offset, destination, bytes) {
            assert(offset >= 0 && bytes > 0 && bytes <= fileBytes - offset);
            const buffer = Buffer.from(memory.buffer, destination >>> 0, bytes);
            assert.equal(fs.readSync(fd, buffer, 0, bytes, Number(lba) * sector + offset), bytes);
            ++compares;
        },
    };
    for (const entry of WebAssembly.Module.imports(module))
        assert(entry.module === "env" && Object.hasOwn(imports, entry.name), `unhandled import ${entry.name}`);
    const instance = new WebAssembly.Instance(module, {env: imports});
    memory = instance.exports.memory;
    if (native === "gallery_texture_join_test") {
        assert.equal(instance.exports.gallery_texture_join_test(), 0);
        assert(compares === 6);
        console.log("PASS real SzFile and Graphics residency join, three native bindings, upload failure and lease release");
        console.log("PASS first CPU window reused before sampling, exact VRAM bytes, no I/O on hit, pins through COMPLETE");
    } else if (native) {
        assert.equal(instance.exports.gallery_native_queue_test(), 0);
        assert(compares >= 10);
        console.log("PASS native PICTURE.VQ path and tail, cache hit during peer I/O, CRC rejection and clean retry");
        console.log("PASS pinned window, late cancellation, short read, wrong file extent and stale row ticket");
    } else if (model) {
        assert.equal(instance.exports.model_range_test(), 0);
        assert(compares >= 42);
        console.log("PASS model range through real SzFile and /cd bridge, all 14 members byte-identical");
        console.log("PASS tail/digest rejection, extent/short reads, lease, delayed destruction, stale generation and retry");
    } else {
        assert.equal(instance.exports.gallery_queue_test(), 0);
        assert(compares >= 11);
        console.log("PASS real SzFile queue + /cd bridge, original byte identity and tail, exact bounds,");
        console.log("queued cancel, late completion and destruction after active cancel, short read and retry");
    }
} finally {
    fs.closeSync(fd);
}
