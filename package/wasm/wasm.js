function makeOutput(suppressInfos, suppressErrors) {
    return {
        print: suppressInfos ? () => {} : console.log,
        printError: suppressErrors ? () => {} : console.error
    };
}

var output = makeOutput(false, false);

function print(...a) {
    output.print(...a);
}
function printError(...a) {
    output.printError(...a);
}

/*
if ("serviceWorker" in navigator) {
    navigator.serviceWorker.register("serviceworker.js").then(
        (registration) => {
            print("Custom header service worker registered: ", registration.scope);
        },
        (error) => {
            throw "Custom header service worker failed to register: " + error;
        }
    );
    navigator.serviceWorker.ready.then(
        (registration) => {
            if (registration.active && !navigator.serviceWorker.controller) {
                window.location.reload();
            }
        }
    );
} 
else {
    throw "Service workers are not supported";
}
*/

if (!crossOriginIsolated) {
    printError("[PLATFORM] Page is not cross-origin isolated");
}

const WASM_BINARY = document.currentScript.getAttribute('binary');
const SHADER_CONST_BUFFERS_REUSE_MAX = 2048;
const DYNAMIC_VBUFFER_MAX = 1024 * 1024 * 3;
const DYNAMIC_IBUFFER_MAX = 1024 * 1024 * 3;

const FRAME_CONST_BINDING_INDEX = 0;
const DRAW_CONST_BINDING_INDEX = 1;
const TEXTURE_SLOTS = [0, 1, 2, 3, 4, 5, 6, 7];
const POINTER_DOWN = 1;
const POINTER_MOVE = 2;
const POINTER_HOVER = 3;
const POINTER_UP = 4;
const POINTER_CANCEL = 5;
const KEYBOARD_PRESS = 0;
const KEYBOARD_RELEASE = 1;
const GAMEPAD_AXIS = 0;
const GAMEPAD_PRESSED = 1;
const GAMEPAD_RELEASED = 2;
const GAMEPAD_MENU = 3;
const GAMEPAD_BUTTONS = [12, 15, 14, 13, 3, 1, 2, 0]; // left (d-pad) and right north/east/west/south
const GAMEPAD_MENU_BUTTON = 9;
const GAMEPAD_DEAD_ZONE = 0.15;
const IS_EDITOR = document.getElementById("editor") != null;

class EventType {
    static INIT  = 1
    static READY = 2
    static BTASK = 3
    static FTASK = 4
}

var instance = null;
var memory = new WebAssembly.Memory({ initial: 8, maximum: 65536, shared: true });
var worker = new Worker("worker.js");
var canvas = document.getElementById("render_target");
var eventSource = document.getElementById("editor") || document.getElementById("render_target");
var targetWidth = window.devicePixelRatio * canvas.scrollWidth;
var targetHeight = window.devicePixelRatio * canvas.scrollHeight;
var targetPixelRatio = window.devicePixelRatio;
var activePointerIDs = {};
var prevFrameTimeStamp = null;
var glShaderIDCounter = 0x10000000;
var glBufferIDCounter = 0x20000000;
var glTextureIDCounter = 0x30000000;
var glFrameBufferIDCounter = 0x40000000;
var gldynamic = {};
var glshaders = {};
var glbuffers = {};
var gltextures = {};
var glsamplers = {};
var glframebuffers = {};
var glcontext = canvas.getContext("webgl2", { antialias: false, depth: false, stencil: false, desynchronized: true, preserveDrawingBuffer: true });
var glPolygonMode = glcontext.getExtension("WEBGL_polygon_mode");
var glEnabledAttribCount = 0;
var shaderConstantBuffers = [];
var shaderConstantIndex = 0;
var uniformInstanceCountLocation = null;
var resizeTimeoutHandler = null;
var refreshCounter = 0;
var uiEditor = { msgHandler: null, sendMsg: function(msg, data) {} };
var keyCount = 0;
var fileQueue = Promise.resolve();

const keyboardMap = {
    KeyA: 0,  KeyB:  1, KeyC:  2, KeyD:  3, KeyE:  4, KeyF:  5, KeyG:  6, KeyH:  7, KeyI:  8, KeyJ:  9, KeyK: 10, KeyL: 11, KeyM: 12, KeyN: 13, KeyO: 14,
    KeyP: 15, KeyQ: 16, KeyR: 17, KeyS: 18, KeyT: 19, KeyU: 20, KeyV: 21, KeyW: 22, KeyX: 23, KeyY: 24, KeyZ: 25,
    Digit0: 26, Digit1: 27, Digit2: 28, Digit3: 29, Digit4: 30, Digit5: 31, Digit6: 32, Digit7: 33, Digit8: 34, Digit9: 35,
    ArrowLeft: 36, ArrowRight: 37, ArrowUp: 38, ArrowDown: 39,
    Space: 40, Enter: 41, Tab: 42,
    F1: 43, F2: 44, F3: 45, F4: 46, F5: 47, F6: 48, F7: 49, F8: 50, F9: 51, F10: 52
}
const keyboardActiveKeys = {}
const gamepadStates = [];

const vertexAttribFunctions = [
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  2, glcontext.HALF_FLOAT, false, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  4, glcontext.HALF_FLOAT, false, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  1, glcontext.FLOAT, false, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  2, glcontext.FLOAT, false, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  3, glcontext.FLOAT, false, stride, offset); return 12; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  4, glcontext.FLOAT, false, stride, offset); return 16; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 2, glcontext.SHORT, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 4, glcontext.SHORT, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 2, glcontext.UNSIGNED_SHORT, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 4, glcontext.UNSIGNED_SHORT, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  2, glcontext.SHORT, true, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  4, glcontext.SHORT, true, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  2, glcontext.UNSIGNED_SHORT, true, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  4, glcontext.UNSIGNED_SHORT, true, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 4, glcontext.UNSIGNED_BYTE, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribPointer(index,  4, glcontext.UNSIGNED_BYTE, true, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 1, glcontext.INT, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 2, glcontext.INT, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 3, glcontext.INT, stride, offset); return 12; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 4, glcontext.INT, stride, offset); return 16; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 1, glcontext.UNSIGNED_INT, stride, offset); return 4; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 2, glcontext.UNSIGNED_INT, stride, offset); return 8; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 3, glcontext.UNSIGNED_INT, stride, offset); return 12; },
    (index, stride, offset) => { glcontext.vertexAttribIPointer(index, 4, glcontext.UNSIGNED_INT, stride, offset); return 16; },
];
function fixedArraysToUniforms(src, fixedArrays) {
    return src.replace(/const mediump (\w+) (fixed_\w+)\[(\d+)\] = \w+\[\]\(([\s\S]*?)\);/g, (match, type, name, count, body) => {
        fixedArrays[name] = { type, data: body.replace(/\/\*.*?\*\/|\w+\(/g, '').match(/-?[\d.]+(e-?\d+)?/g).map(Number) };
        return `uniform mediump ${type} ${name}[${count}];`;
    });
}
function texelArray(type, offset, length) {
    if (type == glcontext.FLOAT) return new Float32Array(memory.buffer, offset, length / 4);
    if (type == glcontext.HALF_FLOAT) return new Uint16Array(memory.buffer, offset, length / 2);
    return new Uint8Array(memory.buffer, offset, length);
}
const dtypes = {
    0: function() {},
    1: function() {
        glcontext.disable(glcontext.DEPTH_TEST);
        glcontext.depthMask(true);
    },
    2: function() {
        glcontext.enable(glcontext.DEPTH_TEST);
        glcontext.depthMask(false);
    },
    3: function() {
        glcontext.enable(glcontext.DEPTH_TEST);
        glcontext.depthMask(true);
    },            
};
const btypes = {
    0: function() {},
    1: function() {
        glcontext.disable(glcontext.BLEND);
    },
    2: function() {
        glcontext.enable(glcontext.BLEND);
        glcontext.blendEquation(glcontext.FUNC_ADD);
        glcontext.blendFunc(glcontext.SRC_ALPHA, glcontext.ONE_MINUS_SRC_ALPHA);
    },
    3: function() {
        glcontext.enable(glcontext.BLEND);
        glcontext.blendEquation(glcontext.FUNC_ADD);
        glcontext.blendFuncSeparate(glcontext.SRC_ALPHA, glcontext.ONE, glcontext.ONE, glcontext.ONE);
    },
};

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
        js_dbg: (arg0, arg1, arg2) => console.log("!!!> " + arg0 + " | " + arg1 + " | " + arg2),
        js_suppress: function(infos, errors) {
            output = makeOutput(infos, errors);
        },
        js_log: function(str, len, error) {
            const u16str = new Uint16Array(memory.buffer, str, len);
            (error ? printError : print)(String.fromCharCode(...u16str));
        },
        js_time: () => performance.now(),
        js_exit: function(code) {
            window.location.href = "/" + (code == 0 ? "success" : "fail");
        },
        js_task: function(task) {
            worker.postMessage({type: EventType.BTASK, task: task});
        },
        js_fetch: function(block, pathLen) {
            const { print, printError } = output;
            const u16path = new Uint16Array(memory.buffer, block, pathLen);
            const path = String.fromCharCode(...u16path);

            fileQueue = fileQueue.then(() => fetch(path.split('/').map(encodeURIComponent).join('/'), {cache: "no-store"})).then(response => {
                if (response.ok) {
                    return response.arrayBuffer();
                }
                throw response.status + " " + response.statusText;
            }).then(buffer => {
                const data = instance.exports.malloc(buffer.byteLength);
                const u8data = new Uint8Array(memory.buffer, data, buffer.byteLength);
                u8data.set(new Uint8Array(buffer));
                print("[WASM] " + path + " loaded successfully " + buffer.byteLength);
                return [data, buffer.byteLength];
            }, error => {
                printError("[WASM] " + path + " loading failed with " + error);
                return [0, 0];
            })
            .then(([data, length]) => {
                instance.exports.fileLoaded(block, pathLen, data, length);
            });
        },
        js_save: function(block, pathLen, data, dataLen) {
            const { print, printError } = output;
            const u16path = new Uint16Array(memory.buffer, block, pathLen);
            const path = String.fromCharCode(...u16path);
            
            if (editorRootDirectory) {
                fileQueue = fileQueue.then(() => editorRootDirectory.getDirectoryHandle("resources")).then(async handle => {
                    const pathParts = path.split('/');
                    for (let i = 0; i < pathParts.length; i++) {
                        if (i == pathParts.length - 1) {
                            let file = await handle.getFileHandle(pathParts[i], { create: !!data });
                            if (data) {
                                writable = await file.createWritable();
                                const u8sharedData = new Uint8Array(memory.buffer, data, dataLen);
                                const u8data = new ArrayBuffer(u8sharedData.byteLength);
                                new Uint8Array(u8data).set(new Uint8Array(u8sharedData));
                                await writable.write(u8data);
                                await writable.truncate(dataLen);
                                await writable.close();
                                print("[WASM] " + path + " saved successfully");
                                instance.exports.fileSaved(block, pathLen, true);
                                instance.exports.free(data);
                            }
                            else {
                                await file.remove();
                                instance.exports.fileSaved(block, pathLen, true);
                            }
                        }
                        else {
                            handle = await handle.getDirectoryHandle(pathParts[i], { create: !!data });
                        }
                    }
                })
                .catch(error => {
                    printError("[WASM] " + path + " saving failed with " + error);
                    instance.exports.fileSaved(block, pathLen, false);
                });
            }
            else {
                fileQueue = fileQueue.then(() => instance.exports.fileSaved(block, pathLen, false));
            }
        },
        js_editorMsg: function(msg, msglen, data, dataLen) {
            const u8msg = new Uint8Array(memory.buffer, msg, msglen);
            const u8data = new Uint8Array(memory.buffer, data, dataLen);
            const handler = uiEditor[String.fromCharCode(...u8msg)];

            if (handler) {
                handler(String.fromCharCode(...u8data));
            }
        },
        abort: function() {
            throw "aborted";
        },
        webgl_createProgram: function(vsrc, vlen, fsrc, flen, suppressErrors) {
            const fixedArrays = {};
            const vsstr = fixedArraysToUniforms(String.fromCharCode(...new Uint16Array(memory.buffer, vsrc, vlen)), fixedArrays);
            const fsstr = fixedArraysToUniforms(String.fromCharCode(...new Uint16Array(memory.buffer, fsrc, flen)), fixedArrays);
            const vshader = glcontext.createShader(glcontext.VERTEX_SHADER);
            const fshader = glcontext.createShader(glcontext.FRAGMENT_SHADER);
            const program = glcontext.createProgram();

            glcontext.shaderSource(vshader, vsstr);
            glcontext.shaderSource(fshader, fsstr);
            glcontext.compileShader(vshader);
            glcontext.compileShader(fshader);

            if (glcontext.getShaderParameter(vshader, glcontext.COMPILE_STATUS)) {
                if (glcontext.getShaderParameter(fshader, glcontext.COMPILE_STATUS)) {
                    glcontext.attachShader(program, vshader);
                    glcontext.attachShader(program, fshader);
                    glcontext.linkProgram(program);
                    glcontext.validateProgram(program);
                    glcontext.uniformBlockBinding(program, glcontext.getUniformBlockIndex(program, "_FrameData"), FRAME_CONST_BINDING_INDEX);

                    const cIndex = glcontext.getUniformBlockIndex(program, "_Constants");
                    if (cIndex != 0xFFFFFFFF) {
                        glcontext.uniformBlockBinding(program, glcontext.getUniformBlockIndex(program, "_Constants"), DRAW_CONST_BINDING_INDEX);
                    }
                    
                    program.uniformSamplersLocation = glcontext.getUniformLocation(program, "_samplers");
                    program.uniformSamplerLocations = TEXTURE_SLOTS.map(i =>glcontext.getUniformLocation(program, "_sampler" + i));
                    program.uniformInstanceCountLocation = glcontext.getUniformLocation(program, "_instance_count");

                    glcontext.useProgram(program);
                    for (const [name, {type, data}] of Object.entries(fixedArrays)) {
                        const kind = type[0] == 'i' ? 'iv' : type[0] == 'u' ? 'uiv' : 'fv';
                        const uniformFunction = glcontext['uniform' + (type.match(/\d$/)?.[0] ?? '1') + kind].bind(glcontext);
                        uniformFunction(glcontext.getUniformLocation(program, name), data);
                    }

                    if (glcontext.getProgramParameter(program, glcontext.LINK_STATUS)) {
                        glcontext.deleteShader(vshader);
                        glcontext.deleteShader(fshader);
                        glshaders[glShaderIDCounter] = program;
                        return glShaderIDCounter++;
                    }
                    else if (!suppressErrors) {
                        printError("[WebGL link] " + glcontext.getProgramInfoLog(program));
                        printError(vsstr + "-----\n" + fsstr);
                    }
                }
                else if (!suppressErrors) {
                    printError("[WebGL fs] " + glcontext.getShaderInfoLog(fshader));
                    printError(fsstr);
                }
            }
            else if (!suppressErrors) {
                printError("[WebGL vs] " + glcontext.getShaderInfoLog(vshader));
                printError(vsstr);
            }

            glcontext.deleteShader(vshader);
            glcontext.deleteShader(fshader);
            glcontext.deleteProgram(program);
            return 0;
        },
        webgl_createData: function(layout, layoutLen, ptr, dataLen, stride, idx, icount) {
            const u8mem = new Uint8Array(memory.buffer, ptr, dataLen);
            const lmem = new Uint8Array(memory.buffer, layout, layoutLen);
            const vao = glcontext.createVertexArray();
            const vbo = glcontext.createBuffer();
            var ibo = null;

            glcontext.bindVertexArray(vao);
            glcontext.bindBuffer(glcontext.ARRAY_BUFFER, vbo);
            glcontext.bufferData(glcontext.ARRAY_BUFFER, u8mem, glcontext.STATIC_DRAW);

            for (let i = 0, offset = 0; i < layoutLen; i++) {
                glcontext.enableVertexAttribArray(i);
                offset += vertexAttribFunctions[lmem[i]](i, stride, offset);
            }

            if (idx) {
                const imem = new Uint32Array(memory.buffer, idx, icount);
                ibo = glcontext.createBuffer();
                glcontext.bindBuffer(glcontext.ELEMENT_ARRAY_BUFFER, ibo);
                glcontext.bufferData(glcontext.ELEMENT_ARRAY_BUFFER, imem, glcontext.STATIC_DRAW);
            }
            
            glcontext.bindVertexArray(null);
            glcontext.bindBuffer(glcontext.ELEMENT_ARRAY_BUFFER, null);
            glcontext.bindBuffer(glcontext.ARRAY_BUFFER, null);
            glbuffers[glBufferIDCounter] = {
                indexes: ibo,
                buffer: vbo,
                layout: vao,
                attributes: lmem.slice(),
                stride: stride
            };

            return glBufferIDCounter++;
        },
        webgl_createTexture(format, internal, type, size, w, h, mipAddresses, mipCount) {
            const mipPtrs = new Uint32Array(memory.buffer, mipAddresses, mipCount);
            const texture = glcontext.createTexture();
            glcontext.activeTexture(glcontext.TEXTURE0);
            glcontext.bindTexture(glcontext.TEXTURE_2D, texture);
            glcontext.texStorage2D(glcontext.TEXTURE_2D, mipCount, internal, w, h);

            for (let i = 0; i < mipCount; i++) {
                const mw = Math.max(w >> i, 1);
                const mh = Math.max(h >> i, 1);
                const mipData = texelArray(type, mipPtrs[i], mw * mh * size);
                glcontext.pixelStorei(glcontext.UNPACK_ALIGNMENT, 1);
                glcontext.texSubImage2D(glcontext.TEXTURE_2D, i, 0, 0, mw, mh, format, type, mipData);
            }

            glcontext.bindTexture(glcontext.TEXTURE_2D, null);
            gltextures[glTextureIDCounter] = texture;
            return glTextureIDCounter++;
        },
        webgl_createCubeTexture(format, internal, type, size, w, h, faces) {
            const faceLength = w * h * size;
            const texture = glcontext.createTexture();
            glcontext.activeTexture(glcontext.TEXTURE0);
            glcontext.bindTexture(glcontext.TEXTURE_CUBE_MAP, texture);
            glcontext.texStorage2D(glcontext.TEXTURE_CUBE_MAP, 1, internal, w, h);

            for (let i = 0; i < 6; i++) {
                const faceData = texelArray(type, faces + i * faceLength, faceLength);
                glcontext.pixelStorei(glcontext.UNPACK_ALIGNMENT, 1);
                glcontext.texSubImage2D(glcontext.TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, 0, 0, w, h, format, type, faceData);
            }

            glcontext.bindTexture(glcontext.TEXTURE_CUBE_MAP, null);
            gltextures[glTextureIDCounter] = texture;
            return glTextureIDCounter++;
        },
        webgl_createTarget(format, internal, type, w, h, count, enableDepth, msaa, textures) {
            const texarray = new Uint32Array(memory.buffer, textures, count + 1);
            const frameBuffer = glcontext.createFramebuffer();

            texarray[0] = 0;
            glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, frameBuffer);
            glcontext.activeTexture(glcontext.TEXTURE0);
            var result = {fb: frameBuffer, depth: null, attachments: [], w: w, h: h, msaaFb: null, renderbuffers: []};

            if (enableDepth && msaa == 1) {
                const texture = glcontext.createTexture();
                glcontext.bindTexture(glcontext.TEXTURE_2D, texture);
                glcontext.texStorage2D(glcontext.TEXTURE_2D, 1, glcontext.DEPTH_COMPONENT32F, w, h);
                glcontext.bindTexture(glcontext.TEXTURE_2D, null);
                glcontext.framebufferTexture2D(glcontext.FRAMEBUFFER, glcontext.DEPTH_ATTACHMENT, glcontext.TEXTURE_2D, texture, 0);
                gltextures[glTextureIDCounter] = texture;
                texarray[0] = glTextureIDCounter++;
                result.depth = texture;
            }
            for (let i = 0; i < count; i++) {
                const texture = glcontext.createTexture();
                glcontext.bindTexture(glcontext.TEXTURE_2D, texture);
                glcontext.texStorage2D(glcontext.TEXTURE_2D, 1, internal, w, h);
                glcontext.bindTexture(glcontext.TEXTURE_2D, null);
                glcontext.framebufferTexture2D(glcontext.FRAMEBUFFER, glcontext.COLOR_ATTACHMENT0 + i, glcontext.TEXTURE_2D, texture, 0);
                gltextures[glTextureIDCounter] = texture;
                texarray[i + 1] = glTextureIDCounter++;
                result.attachments[i] = glcontext.COLOR_ATTACHMENT0 + i;
            }
            if (msaa > 1) {
                const createRenderbuffer = (attachment, internal) => {
                    const renderbuffer = glcontext.createRenderbuffer();
                    glcontext.bindRenderbuffer(glcontext.RENDERBUFFER, renderbuffer);
                    glcontext.renderbufferStorageMultisample(glcontext.RENDERBUFFER, msaa, internal, w, h);
                    glcontext.framebufferRenderbuffer(glcontext.FRAMEBUFFER, attachment, glcontext.RENDERBUFFER, renderbuffer);
                    result.renderbuffers.push(renderbuffer);
                };

                result.msaaFb = glcontext.createFramebuffer();
                glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, result.msaaFb);
                result.attachments.forEach(attachment => createRenderbuffer(attachment, internal));

                if (enableDepth) {
                    createRenderbuffer(glcontext.DEPTH_ATTACHMENT, glcontext.DEPTH_COMPONENT32F);
                }
                glcontext.bindRenderbuffer(glcontext.RENDERBUFFER, null);
            }
            if (glcontext.checkFramebufferStatus(glcontext.FRAMEBUFFER) != glcontext.FRAMEBUFFER_COMPLETE) {
                printError("[WebGL] Framebuffer is not complete");
                return 0;
            }

            glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, null);
            glframebuffers[glFrameBufferIDCounter] = result;
            return glFrameBufferIDCounter++;
        },
        webgl_deleteProgram(id) {
            const program = glshaders[id]
            glcontext.deleteProgram(program);
            glshaders[id] = null;
        },
        webgl_deleteData(id) {
            const data = glbuffers[id]
            glcontext.deleteBuffer(data.vbo);
            glcontext.deleteBuffer(data.ibo);
            glcontext.deleteVertexArray(data.vao);
            glbuffers[id] = null;
        },
        webgl_deleteTexture(id) {
            const texture = gltextures[id]
            glcontext.deleteTexture(texture);
            gltextures[id] = null;
        },
        webgl_deleteTarget(id) {
            const target = glframebuffers[id]
            glcontext.deleteFramebuffer(target.fb);
            glcontext.deleteFramebuffer(target.msaaFb);
            target.renderbuffers.forEach(renderbuffer => glcontext.deleteRenderbuffer(renderbuffer));
            glframebuffers[id] = null;
        },
        webgl_readPixels(ptr, w, h) {
            const u8mem = new Uint8Array(memory.buffer, ptr, w * h * 4);
            glcontext.bindFramebuffer(glcontext.READ_FRAMEBUFFER, glframebuffers[0].fb);
            glcontext.readBuffer(glcontext.COLOR_ATTACHMENT0);
            glcontext.readPixels(0, 0, w, h, glcontext.RGBA, glcontext.UNSIGNED_BYTE, u8mem);
            glcontext.bindFramebuffer(glcontext.READ_FRAMEBUFFER, null);
        },
        webgl_viewPort(w, h) {
            glcontext.viewport(0, 0, w, h);
        },
        webgl_setScissor(x, y, w, h) {
            glcontext.enable(glcontext.SCISSOR_TEST);
            glcontext.scissor(x, y, w, h);
        },
        webgl_setWireframe(enabled) {
            glPolygonMode?.polygonModeWEBGL(glcontext.FRONT_AND_BACK, enabled ? glPolygonMode.LINE_WEBGL : glPolygonMode.FILL_WEBGL);
        },
        webgl_beginTarget: function(frameBufferID, depth, mask, r, g, b, a, d) {
            const target = glframebuffers[frameBufferID];
            glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, target.msaaFb ?? target.fb);
            glcontext.disable(glcontext.SCISSOR_TEST);
            
            if (depth) {
                const depthTexture = gltextures[depth]
                glcontext.framebufferTexture2D(glcontext.FRAMEBUFFER, glcontext.DEPTH_ATTACHMENT, glcontext.TEXTURE_2D, depthTexture, 0);

                for (const i of TEXTURE_SLOTS) {
                    glcontext.activeTexture(glcontext.TEXTURE0 + i);
                    glcontext.bindTexture(glcontext.TEXTURE_2D, null);
                }
            }

            glcontext.drawBuffers(target.attachments);

            if (mask) {
                glcontext.depthMask(true);
                glcontext.clearColor(r, g, b, a);
                glcontext.clearDepth(d);
                glcontext.clear(mask);
            }
        },
        webgl_endTarget: function(frameBufferID, depth) {
            const target = glframebuffers[frameBufferID];
            if (depth) {
                glcontext.framebufferTexture2D(glcontext.FRAMEBUFFER, glcontext.DEPTH_ATTACHMENT, glcontext.TEXTURE_2D, target.depth, 0);
                glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, null);
            }
            if (target.msaaFb) {
                glcontext.disable(glcontext.SCISSOR_TEST);
                glcontext.bindFramebuffer(glcontext.READ_FRAMEBUFFER, target.msaaFb);
                glcontext.bindFramebuffer(glcontext.DRAW_FRAMEBUFFER, target.fb);

                for (const attachment of target.attachments) {
                    glcontext.readBuffer(attachment);
                    glcontext.drawBuffers(target.attachments.map(a => a == attachment ? a : glcontext.NONE));
                    glcontext.blitFramebuffer(0, 0, target.w, target.h, 0, 0, target.w, target.h, glcontext.COLOR_BUFFER_BIT, glcontext.NEAREST);
                }
                glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, null);
            }
        },
        webgl_applyShader: function(shaderID, dtype, btype) {
            const program = glshaders[shaderID];

            glcontext.useProgram(program);
            if (program.uniformSamplersLocation) {
                glcontext.uniform1iv(program.uniformSamplersLocation, TEXTURE_SLOTS)
            }
            program.uniformSamplerLocations.forEach((location, i) => location && glcontext.uniform1i(location, i));
            uniformInstanceCountLocation = program.uniformInstanceCountLocation;

            dtypes[dtype]();
            btypes[btype]();
        },
        webgl_applyConstants: function(index, ptr, len) {
            const u8mem = new Uint8Array(memory.buffer, ptr, len);
            glcontext.bindBuffer(glcontext.UNIFORM_BUFFER, shaderConstantBuffers[shaderConstantIndex]);
            glcontext.bufferData(glcontext.UNIFORM_BUFFER, u8mem, glcontext.DYNAMIC_DRAW);
            glcontext.bindBufferBase(glcontext.UNIFORM_BUFFER, index, shaderConstantBuffers[shaderConstantIndex]);
            shaderConstantIndex = (shaderConstantIndex + 1) % SHADER_CONST_BUFFERS_REUSE_MAX;
        },
        webgl_applyTexture: function(index, textureID, samplingType, cube) {
            const texture = gltextures[textureID];
            glcontext.activeTexture(glcontext.TEXTURE0 + index);
            glcontext.bindTexture(cube ? glcontext.TEXTURE_CUBE_MAP : glcontext.TEXTURE_2D, texture);
            glcontext.bindSampler(index, glsamplers[samplingType]);
        },
        webgl_drawDefault: function(buffer, start, vertexCount, instanceCount, topology) {
            if (uniformInstanceCountLocation) {
                glcontext.uniform1i(uniformInstanceCountLocation, 1);
            }
            glcontext.bindVertexArray(glbuffers[buffer].layout);
            glcontext.drawArraysInstanced(topology, start, vertexCount, instanceCount);
        },
        webgl_drawIndexed: function(buffer, start, indexCount, instanceCount, topology) {
            glcontext.bindVertexArray(glbuffers[buffer].layout);
            glcontext.drawElementsInstanced(topology, indexCount, glcontext.UNSIGNED_INT, start * 4, instanceCount);
        },
        webgl_drawWithRepeat: function(buffer, attrCount, instanceCount, vertexCount, totalInstCount, start, topology) {
            const data = glbuffers[buffer];
            if (uniformInstanceCountLocation) {
                glcontext.uniform1i(uniformInstanceCountLocation, instanceCount);
            }
            glcontext.bindVertexArray(data.layout);
            glcontext.bindBuffer(glcontext.ARRAY_BUFFER, data.buffer);
            for (let i = 0, offset = start * data.stride; i < attrCount; i++) {
                glcontext.vertexAttribDivisor(i, instanceCount);
                offset += vertexAttribFunctions[data.attributes[i]](i, data.stride, offset);
            }
            glcontext.drawArraysInstanced(topology, 0, vertexCount, totalInstCount);
        },
        webgl_drawDynamic: function(layout, layoutLen, ptr, dataLen, stride, idx, icount, repeat, topology) {
            const u8mem = new Uint8Array(memory.buffer, ptr, dataLen);
            const lmem = new Uint8Array(memory.buffer, layout, layoutLen);

            if (gldynamic.voffset + dataLen > DYNAMIC_VBUFFER_MAX || gldynamic.ioffset + 4 * icount > DYNAMIC_IBUFFER_MAX) {
                gldynamic.voffset = 0;
                gldynamic.ioffset = 0;
            }

            glcontext.bindVertexArray(gldynamic.layout);
            glcontext.bindBuffer(glcontext.ARRAY_BUFFER, gldynamic.vbuffer);
            glcontext.bufferSubData(glcontext.ARRAY_BUFFER, gldynamic.voffset, u8mem);
            
            for (let i = 0, offset = 0; i < layoutLen; i++) {
                glcontext.enableVertexAttribArray(i);
                glcontext.vertexAttribDivisor(i, repeat > 1);
                offset += vertexAttribFunctions[lmem[i]](i, stride, offset + gldynamic.voffset);
            }
            if (gldynamic.lastActiveAttribs > layoutLen) {
                for (let i = layoutLen; i < gldynamic.lastActiveAttribs; i++) {
                    glcontext.disableVertexAttribArray(i);
                }
            }
            gldynamic.lastActiveAttribs = layoutLen;

            if (uniformInstanceCountLocation) {
                glcontext.uniform1i(uniformInstanceCountLocation, 1);
            }
            if (repeat > 1) {
                glcontext.drawArraysInstanced(topology, 0, repeat, dataLen / stride);
            }
            else {
                if (idx) {
                    const imem = new Uint32Array(memory.buffer, idx, icount);
                    glcontext.bindBuffer(glcontext.ELEMENT_ARRAY_BUFFER, gldynamic.ibuffer);
                    glcontext.bufferSubData(glcontext.ELEMENT_ARRAY_BUFFER, gldynamic.ioffset, imem);
                    glcontext.drawElements(topology, icount, glcontext.UNSIGNED_INT, gldynamic.ioffset);
                }
                else {
                    glcontext.drawArrays(topology, 0, dataLen / stride);
                }
            }

            gldynamic.voffset = (gldynamic.voffset + dataLen + 15) & ~15;
            gldynamic.ioffset = (gldynamic.ioffset + 4 * icount + 15) & ~15;
        }   
    }
};

//navigator.serviceWorker.controller != null && 
if (glcontext != null) {
    WebAssembly.instantiateStreaming(fetch(WASM_BINARY, {cache: "no-store"}), imports).then(m => {
        instance = m.instance;
        instance.exports.__init();

        if (instance.exports.__wasm_call_ctors) {
            instance.exports.__wasm_call_ctors();
        }

        const module = m.module;
        worker.postMessage({type: EventType.INIT, module: module, memory: memory}); //
    });
}
else {
    throw "[WebGL] Failed to initialize";
}

function recreateDefaultFBO() {
    const defaultFBO = glcontext.createFramebuffer();
    const defaultDepth = glcontext.createTexture();
    const defaultTarget = glcontext.createTexture();
    glcontext.activeTexture(glcontext.TEXTURE0);
    glcontext.bindTexture(glcontext.TEXTURE_2D, defaultTarget);
    glcontext.texImage2D(glcontext.TEXTURE_2D, 0, glcontext.RGBA8, targetWidth, targetHeight, 0, glcontext.RGBA, glcontext.UNSIGNED_BYTE, null);
    glcontext.bindTexture(glcontext.TEXTURE_2D, defaultDepth);
    glcontext.texImage2D(glcontext.TEXTURE_2D, 0, glcontext.DEPTH_COMPONENT32F, targetWidth, targetHeight, 0, glcontext.DEPTH_COMPONENT, glcontext.FLOAT, null);
    glcontext.bindTexture(glcontext.TEXTURE_2D, null);
    glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, defaultFBO);
    glcontext.framebufferTexture2D(glcontext.FRAMEBUFFER, glcontext.COLOR_ATTACHMENT0, glcontext.TEXTURE_2D, defaultTarget, 0);
    glcontext.framebufferTexture2D(glcontext.FRAMEBUFFER, glcontext.DEPTH_ATTACHMENT, glcontext.TEXTURE_2D, defaultDepth, 0);
    glcontext.bindFramebuffer(glcontext.FRAMEBUFFER, null);
    glframebuffers[0] = {fb: defaultFBO, depth: defaultDepth, attachments: [glcontext.COLOR_ATTACHMENT0]};
}

worker.onmessage = (msg) => {
    if (msg.data.type == EventType.READY) {
        canvas.width = targetWidth;
        canvas.height = targetHeight;
        
        if (glcontext.getParameter(glcontext.MAX_COLOR_ATTACHMENTS) < 4) {
            printError("[WebGL] Max fb attachment count is too low");
            throw new Error;
        }
        if (glcontext.getExtension("EXT_color_buffer_float") == null) {
            printError("[WebGL] Float textures aren't supported");
            throw new Error;
        }

        glsamplers[0] = glcontext.createSampler();
        glcontext.samplerParameteri(glsamplers[0], glcontext.TEXTURE_MIN_FILTER, glcontext.NEAREST_MIPMAP_NEAREST);
        glcontext.samplerParameteri(glsamplers[0], glcontext.TEXTURE_MAG_FILTER, glcontext.NEAREST);
        glcontext.samplerParameteri(glsamplers[0], glcontext.TEXTURE_WRAP_S, glcontext.REPEAT);
        glcontext.samplerParameteri(glsamplers[0], glcontext.TEXTURE_WRAP_T, glcontext.REPEAT);

        glsamplers[1] = glcontext.createSampler();
        glcontext.samplerParameteri(glsamplers[1], glcontext.TEXTURE_MIN_FILTER, glcontext.LINEAR_MIPMAP_LINEAR);
        glcontext.samplerParameteri(glsamplers[1], glcontext.TEXTURE_MAG_FILTER, glcontext.LINEAR);
        glcontext.samplerParameteri(glsamplers[1], glcontext.TEXTURE_WRAP_S, glcontext.REPEAT);
        glcontext.samplerParameteri(glsamplers[1], glcontext.TEXTURE_WRAP_T, glcontext.REPEAT);

        for (let i = 0; i < SHADER_CONST_BUFFERS_REUSE_MAX; i++) {
            shaderConstantBuffers[i] = glcontext.createBuffer();
        }
        
        glbuffers[0] = {
            buffer: glcontext.createBuffer(),
            layout: glcontext.createVertexArray()
        };
        glcontext.bindVertexArray(glbuffers[0].layout);
        glcontext.bindBuffer(glcontext.ARRAY_BUFFER, glbuffers[0].buffer);
        glcontext.enableVertexAttribArray(0);
        glcontext.vertexAttribPointer(0, 1, glcontext.FLOAT, false, 0, 0);
        glcontext.bindVertexArray(null);
        glcontext.bindBuffer(glcontext.ARRAY_BUFFER, null);
        glcontext.depthFunc(glcontext.GREATER);
        glcontext.drawingBufferColorSpace = "display-p3";

        gldynamic = {
            layout: glcontext.createVertexArray(),
            vbuffer: glcontext.createBuffer(),
            ibuffer: glcontext.createBuffer(),
            voffset: 0,
            ioffset: 0,
            lastActiveAttribs: 0
        };
        glcontext.bindVertexArray(gldynamic.layout);
        glcontext.bindBuffer(glcontext.ARRAY_BUFFER, gldynamic.vbuffer);
        glcontext.bufferData(glcontext.ARRAY_BUFFER, DYNAMIC_VBUFFER_MAX, glcontext.DYNAMIC_DRAW);
        glcontext.bindBuffer(glcontext.ELEMENT_ARRAY_BUFFER, gldynamic.ibuffer);
        glcontext.bufferData(glcontext.ELEMENT_ARRAY_BUFFER, DYNAMIC_IBUFFER_MAX, glcontext.DYNAMIC_DRAW);
        glcontext.bindVertexArray(null);
        glcontext.bindBuffer(glcontext.ARRAY_BUFFER, null);
        glcontext.bindBuffer(glcontext.ELEMENT_ARRAY_BUFFER, null);

        recreateDefaultFBO();
        instance.exports.initialize();
        instance.exports.resized(targetWidth, targetHeight, targetPixelRatio);

        function getCoord(event) {
            const rect = canvas.getBoundingClientRect();
            const x = (event.clientX - rect.left) * window.devicePixelRatio;
            const y = (event.clientY - rect.top) * window.devicePixelRatio;
            return [x, y];
        }
        function readGamepad(pad) {
            const pressed = (index) => pad?.buttons[index]?.pressed ?? false;
            const stick = (x, y) => {
                if (pad == null || Math.hypot(pad.axes[x], pad.axes[y]) <= GAMEPAD_DEAD_ZONE) {
                    return [0, 0];
                }
                return [pad.axes[x], -pad.axes[y]];
            };
            return {
                axes: [...stick(0, 1), ...stick(2, 3)],
                buttons: GAMEPAD_BUTTONS.map(pressed),
                menu: pressed(GAMEPAD_MENU_BUTTON)
            };
        }
        function pollGamepads() {
            const pads = navigator.getGamepads?.() ?? [];
            const count = Math.max(pads.length, gamepadStates.length);

            for (let i = 0; i < count; i++) {
                const prev = gamepadStates[i] ?? readGamepad(null);
                const curr = readGamepad(pads[i]);
                const send = (type, button) => instance.exports.gamepadEvent(i, type, ...curr.axes, button);

                if (curr.axes.some((value, k) => value != prev.axes[k])) {
                    send(GAMEPAD_AXIS, -1);
                }
                curr.buttons.forEach((value, k) => {
                    if (value != prev.buttons[k]) {
                        send(value ? GAMEPAD_PRESSED : GAMEPAD_RELEASED, k);
                    }
                });
                if (curr.menu && !prev.menu) {
                    send(GAMEPAD_MENU, -1);
                }
                gamepadStates[i] = curr;
            }
        }
        function onFrame(timestamp) {
            const interval = 1000.0 / 30.0;
            
            if (prevFrameTimeStamp == null) {
                prevFrameTimeStamp = timestamp;
            }

            const dt = timestamp - prevFrameTimeStamp;
            
            if (dt > interval) {
                prevFrameTimeStamp = timestamp;
                glcontext.viewport(0, 0, targetWidth, targetHeight);
                pollGamepads();
                instance.exports.updateFrame(dt / 1000.0);

                glcontext.bindFramebuffer(glcontext.READ_FRAMEBUFFER, glframebuffers[0].fb);
                glcontext.bindFramebuffer(glcontext.DRAW_FRAMEBUFFER, null);
                glcontext.blitFramebuffer(0, targetHeight, targetWidth, 0, 0, 0, targetWidth, targetHeight, glcontext.COLOR_BUFFER_BIT, glcontext.NEAREST);
                uniformInstanceCountLocation = null;
            }

            //throw "test";

            if (IS_EDITOR == false) {
                window.requestAnimationFrame(onFrame);
            }
            else {
                if (keyCount > 0) {
                    window.requestAnimationFrame(onFrame);
                }
                else if (refreshCounter > 0) {
                    refreshCounter -= dt > interval ? 1 : 0;
                    window.requestAnimationFrame(onFrame);
                }
                else {
                    prevFrameTimeStamp = null;
                }
            }
        }
        function refreshFrame(data = 4) {
            if (refreshCounter <= 0) {
                window.requestAnimationFrame(onFrame);
            }
            refreshCounter = Number(data);
        }

        uiEditor.sendMsg = function(msg, data) {
            const msgmem = instance.exports.malloc(msg.length);
            const u8msg = new Uint8Array(memory.buffer, msgmem, msg.length);
            const datamem = instance.exports.malloc(data.length);
            const u8data = new Uint8Array(memory.buffer, datamem, data.length);

            for (let i = 0; i < msg.length; i++) u8msg[i] = msg.charCodeAt(i) & 0xff;
            for (let i = 0; i < data.length; i++) u8data[i] = data.charCodeAt(i) & 0xff;

            instance.exports.editorEvent(msgmem, msg.length, datamem, data.length);
        }
        uiEditor["engine.refresh"] = refreshFrame;

        // start loop
        refreshFrame();

        eventSource.addEventListener("pointerdown", (event) => {
            [x, y] = getCoord(event);
            if (x >= 0 && y >= 0 && x <= targetWidth && y <= targetHeight) {
                activePointerIDs[event.pointerId] = true;
                instance.exports.pointerEvent(POINTER_DOWN, event.pointerId, x, y);
                event.preventDefault();
            }
        });
        eventSource.addEventListener("pointermove", (event) => {
            if (activePointerIDs[event.pointerId]) {
                [x, y] = getCoord(event);
                instance.exports.pointerEvent(POINTER_MOVE, event.pointerId, x, y);
                event.preventDefault();
            }
            else {
                [x, y] = getCoord(event);
                instance.exports.pointerEvent(POINTER_HOVER, event.pointerId, x, y);
                event.preventDefault();                
            }
            refreshFrame();
        });
        eventSource.addEventListener("pointerup", (event) => {
            if (activePointerIDs[event.pointerId]) {
                delete activePointerIDs[event.pointerId];
                [x, y] = getCoord(event);
                instance.exports.pointerEvent(POINTER_UP, event.pointerId, x, y);
                event.preventDefault();
            }
        });
        eventSource.addEventListener("pointercancel", (event) => {
            if (activePointerIDs[event.pointerId]) {
                delete activePointerIDs[event.pointerId];
                [x, y] = getCoord(event);
                instance.exports.pointerEvent(POINTER_CANCEL, event.pointerId, x, y);
                event.preventDefault();
            }
        });
        
        window.addEventListener("resize", (event) => {
            clearTimeout(resizeTimeoutHandler);
            resizeTimeoutHandler = setTimeout(() => {
                const w = window.devicePixelRatio * canvas.scrollWidth;
                const h = window.devicePixelRatio * canvas.scrollHeight;

                if (w > h) {
                    if (w != targetWidth || h != targetHeight || window.devicePixelRatio != targetPixelRatio) {
                        targetWidth = canvas.width = w;
                        targetHeight = canvas.height = h;
                        targetPixelRatio = window.devicePixelRatio;
                        recreateDefaultFBO();
                        instance.exports.resized(targetWidth, targetHeight, targetPixelRatio);
                        print("[PLATFORM] Resized to " + targetWidth + " " + targetHeight);
                    }
                }
            }, 300);
        });

        window.addEventListener("contextmenu", (event) => {
            event.preventDefault();
            return false;
        });
        window.addEventListener("touchend", (event) => {
            event.preventDefault();
            return false;
        });
        window.addEventListener('keydown', function(event) {
            if (event.repeat == false && event.ctrlKey == false && event.metaKey == false && event.shiftKey == false) {
                if (event.code in keyboardMap) {
                    keyboardActiveKeys[event.code] = true;
                    instance.exports.keyboardEvent(KEYBOARD_PRESS, keyboardMap[event.code]);
                    refreshFrame();
                    keyCount++;
                }
            }
        });
        window.addEventListener('keyup', function(event) {
            if (event.repeat == false) {
                if (event.code in keyboardMap && keyboardActiveKeys[event.code]) {
                    delete keyboardActiveKeys[event.code];
                    instance.exports.keyboardEvent(KEYBOARD_RELEASE, keyboardMap[event.code]);
                    refreshFrame();
                    keyCount--;
                }
            }
        });        
        window.addEventListener('wheel', function(event) {
            instance.exports.wheelEvent(event.deltaY);
            refreshFrame();
        });
    }
    if (msg.data.type == EventType.FTASK) {
        instance.exports.taskComplete(msg.data.task);
    }
};
