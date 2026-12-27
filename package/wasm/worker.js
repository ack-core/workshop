class EventType {
    static INIT  = 1
    static READY = 2
    static BTASK = 3
    static FTASK = 4
}

var instance = {};
var memory = {};

onmessage = (msg) => {
    if (msg.data.type == EventType.INIT) {
        memory = msg.data.memory;
        const imports = {
            env: {
                memory: memory,
                tanf: Math.tan,
                sinf: Math.sin,
                cosf: Math.cos,
                acosf: Math.acos,
                atan2f: Math.atan2,
                logf: Math.log,
                expf: Math.exp,
                pow: Math.pow,
                abort: function() {
                    throw "aborted";
                },
                js_dbg: (arg0, arg1, arg2) => { throw "dbg in bg" },
                js_suppress: (infos, errors) => { throw "can't suppress output in background" },
                js_log: function(str, len, error) {
                    const u16str = new Uint16Array(memory.buffer, str, len);
                    (error ? console.error : console.log)(String.fromCharCode(...u16str));
                },
                js_time: () => performance.now(),
                js_exit: (code) => { throw "can't exit from background" },
                js_task: (task) => { throw "can't start task in background" },
                js_fetch: (block, pathLen) => { throw "can't read files in background" },
                js_save: (block, pathLen, data, dataLen) => { throw "can't write files in background" },
                js_editorMsg: (msg, msglen, data, datalen) => { throw "can't message to editor from background" },
                js_canvas_width: () => { throw "can't access canvas from background" },
                js_canvas_height: () => { throw "can't access canvas from background" },
                webgl_createProgram: (vsrc, vlen, fsrc, flen, suppressErrors) => { throw "can't access webgl from background" },
                webgl_createData: (layout, layoutLen, ptr, dataLen, stride, idx, icount) => { throw "can't access webgl from background" },
                webgl_createTexture: (format, internal, type, w, h, mipAddresses, mipCount) => { throw "can't access webgl from background" },
                webgl_createCubeTexture: (format, internal, type, size, w, h, faces) => { throw "can't access webgl from background" },
                webgl_createTarget: (format, internal, type, w, h, count, enableDepth, msaa, textures) => { throw "can't access webgl from background" },
                webgl_deleteProgram: (id) => { throw "can't access webgl from background" },
                webgl_deleteData: (id) => { throw "can't access webgl from background" },
                webgl_deleteTexture: (id) => { throw "can't access webgl from background" },
                webgl_deleteTarget: (id) => { throw "can't access webgl from background" },
                webgl_readPixels: (ptr, w, h) => { throw "can't access webgl from background" },
                webgl_viewPort: (w, h) => { throw "can't access webgl from background" },
                webgl_setScissor: (x, y, w, h) => { throw "can't access webgl from background" },
                webgl_setWireframe: (enabled) => { throw "can't access webgl from background" },
                webgl_beginTarget:(frameBufferID, depth, mask, r, g, b, a, d) => { throw "can't access webgl from background" },
                webgl_endTarget: (frameBufferID, depth) => { throw "can't access webgl from background" },
                webgl_applyShader: (shaderID, ztype, btype) => { throw "can't access webgl from background" },
                webgl_applyConstants: (index, ptr, len) => { throw "can't access webgl from background" },
                webgl_applyTexture: (index, textureID, samplingType, cube) => { throw "can't access webgl from background" },
                webgl_drawDefault: (buffer, start, vertexCount, instanceCount, topology) => { throw "can't access webgl from background" },
                webgl_drawIndexed: (buffer, start, indexCount, instanceCount, topology) => { throw "can't access webgl from background" },
                webgl_drawWithRepeat: (buffer, attrCount, instanceCount, vertexCount, totalInstCount, start, topology) => { throw "can't access webgl from background" },
                webgl_drawDynamic: (layout, layoutLen, ptr, dataLen, stride, idx, icount, repeat, topology) => { throw "can't access webgl from background" }
            }
        };

        WebAssembly.instantiate(msg.data.module, imports).then(m => {
            instance = m;
            postMessage({type: EventType.READY});
        });
    }
    if (msg.data.type == EventType.BTASK) {
        postMessage({type: EventType.FTASK, task: msg.data.task});
    }
};
