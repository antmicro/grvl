// Copyright 2027 Antmicro <antmicro.com>
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

// Runs grvl.wasm, the other part of the web backend, in a page. See docs/src/web.md.
globalThis.grvl = (() => {
    "use strict";

    const scriptUrl = globalThis.document?.currentScript?.src ?? "";
    const encoder = new TextEncoder();
    const decoder = new TextDecoder();

    /// Files by their path from the page, as base64 of their gzip. web/pack.py fills it, other files are fetched.
    const files = {};

    async function load(path) {
        if (path in files) {
            const packed = Uint8Array.from(atob(files[path]), (c) => c.charCodeAt(0));
            const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream("gzip"));
            return new Uint8Array(await new Response(stream).arrayBuffer());
        }
        const response = await fetch(path).catch((error) => { throw new Error(`Cannot load ${path}: ${error.message}`); });
        if (!response.ok) {
            throw new Error(`Cannot load ${path}: ${response.status} ${response.statusText}`);
        }
        return new Uint8Array(await response.arrayBuffer());
    }

    // All the instances share the compiled module, but not the memory
    const modules = {};
    const compile = (path) => (modules[path] ??= load(path).then(WebAssembly.compile));

    /// "a/b/../c.xml" -> "a/c.xml". URLs stay as they are.
    function join(directory, path) {
        if (/^([a-z]+:|\/)/i.test(path)) {
            return path;
        }
        const parts = [];
        for (const part of `${directory}/${path}`.split("/")) {
            if (part === ".." && parts.length && parts.at(-1) !== "..") {
                parts.pop();
            } else if (part && part !== ".") {
                parts.push(part);
            }
        }
        return (directory.startsWith("/") ? "/" : "") + parts.join("/");
    }

    const directoryOf = (path) => path.slice(0, path.lastIndexOf("/") + 1);

    /// Loads an XML file and what it includes, as grvl can only read files that are already there.
    async function loadTree(storage, directory, path, text) {
        const bytes = text === undefined ? await load(join(directory, path)) : encoder.encode(text);
        storage.set(path, bytes);
        const source = decoder.decode(bytes).replace(/<!--[^]*?-->/g, "");
        const found = (element, attribute) => Array.from(
            source.matchAll(new RegExp(`<${element}\\b[^>]*?\\s${attribute}\\s*=\\s*["']([^"']+)["']`, "g")), (match) => match[1]);

        await Promise.all([
            ...found("xi:include", "href").map((href) => join(directoryOf(path), href))
                .filter((include) => !storage.has(include))
                .map((include) => loadTree(storage, directory, include)),
            ...found("script", "src").map(async (script) => storage.set(join("", script), await load(join(directory, script)))),
        ]);
    }

    const ENOENT = 44;
    const EBADF = 8;
    const ENOSYS = 52;

    /// The part of WASI that grvl needs: read-only files in memory, clocks and a log.
    function createWasi(storage, clock, memory, log) {
        const ROOT = 3;
        const open = new Map();
        let nextDescriptor = ROOT + 1;
        let line = "";

        const view = () => new DataView(memory().buffer);
        const bytes = (pointer, length) => new Uint8Array(memory().buffer, pointer, length);
        const find = (pointer, length) => storage.get(join("", decoder.decode(bytes(pointer, length))));

        const wasi = {
            fd_prestat_get(descriptor, result) {
                if (descriptor !== ROOT) {
                    return EBADF;
                }
                view().setUint32(result, 0, true);
                view().setUint32(result + 4, 1, true);
                return 0;
            },
            fd_prestat_dir_name(descriptor, pointer) {
                bytes(pointer, 1)[0] = 0x2F; // "/"
                return 0;
            },
            fd_fdstat_get(descriptor, result) {
                const type = descriptor < ROOT ? 2 : descriptor === ROOT ? 3 : open.has(descriptor) ? 4 : 0;
                if (!type) {
                    return EBADF;
                }
                bytes(result, 24).fill(0xFF, 8).fill(0, 0, 8)[0] = type;
                return 0;
            },
            path_filestat_get(descriptor, flags, path, length, result) {
                const data = find(path, length);
                if (!data) {
                    return ENOENT;
                }
                bytes(result, 64).fill(0)[16] = 4;
                view().setBigUint64(result + 32, BigInt(data.length), true);
                return 0;
            },
            path_open(descriptor, lookup, path, length, flags, rights, inherited, mode, result) {
                const data = find(path, length);
                if (!data) {
                    return ENOENT;
                }
                open.set(nextDescriptor, { data, position: 0 });
                view().setUint32(result, nextDescriptor++, true);
                return 0;
            },
            fd_read(descriptor, vectors, count, result) {
                const file = open.get(descriptor);
                if (!file) {
                    return EBADF;
                }
                let total = 0;
                for (let i = 0; i < count; ++i) {
                    const pointer = view().getUint32(vectors + i * 8, true);
                    const length = view().getUint32(vectors + i * 8 + 4, true);
                    const part = file.data.subarray(file.position, file.position + length);
                    bytes(pointer, part.length).set(part);
                    file.position += part.length;
                    total += part.length;
                }
                view().setUint32(result, total, true);
                return 0;
            },
            fd_seek(descriptor, offset, whence, result) {
                const file = open.get(descriptor);
                if (!file) {
                    return EBADF;
                }
                file.position = [0, file.position, file.data.length][whence] + Number(offset);
                view().setBigUint64(result, BigInt(file.position), true);
                return 0;
            },
            fd_tell: (descriptor, result) => wasi.fd_seek(descriptor, 0n, 1, result),
            fd_close: (descriptor) => (open.delete(descriptor) ? 0 : EBADF),
            fd_write(descriptor, vectors, count, result) {
                let total = 0;
                for (let i = 0; i < count; ++i) {
                    const length = view().getUint32(vectors + i * 8 + 4, true);
                    line += decoder.decode(bytes(view().getUint32(vectors + i * 8, true), length));
                    total += length;
                }
                const lines = line.split("\n");
                line = lines.pop();
                lines.forEach((text) => log(1, text));
                view().setUint32(result, total, true);
                return 0;
            },
            clock_time_get(id, precision, result) {
                const time = id === 0 ? clock.date() : clock.now();
                view().setBigUint64(result, BigInt(Math.round(time * 1e6)), true);
                return 0;
            },
            environ_sizes_get(count, size) {
                view().setUint32(count, 0, true);
                view().setUint32(size, 0, true);
                return 0;
            },
            environ_get: () => 0,
            proc_exit(code) {
                throw new Error(`grvl exited with code ${code}`);
            },
        };
        return wasi;
    }

    /// The time since the start, or a time that only step() moves.
    function createClock(manual, date = new Date()) {
        // grvl subtracts from the time, so it can't start from 0
        const START = 1e6;
        const origin = performance.now();
        const clock = {
            time: 0,
            now: () => START + (manual ? clock.time : performance.now() - origin),
            date: () => (manual ? date.getTime() + clock.time : Date.now()),
        };
        return clock;
    }

    // KeyboardEvent.code -> name of the key in grvl and its SDL key symbol. Without the letters and digits.
    const KEYS = {};
    const addKeys = (base, text) => text.trim().split(/\s+/).forEach((entry) => {
        const [code, id, number] = entry.split(":");
        KEYS[code] = { id: id || code.toLowerCase(), symbol: (base | number) >>> 0 };
    });
    addKeys(0, `Escape::27 Backspace::8 Tab::9 Enter::13 Space::32 Delete::127 Minus::45 Equal:equals:61
        BracketLeft:leftbracket:91 BracketRight:rightbracket:93 Backslash::92 Semicolon::59 Quote:apostrophe:39
        Backquote:grave:96 Comma::44 Period::46 Slash::47`);
    addKeys(1 << 30, `CapsLock::57 PrintScreen::70 ScrollLock::71 Pause::72 Insert::73 Home::74 PageUp::75 End::77
        PageDown::78 ArrowRight:right:79 ArrowLeft:left:80 ArrowDown:down:81 ArrowUp:up:82 NumLock::83
        NumpadDivide:kp_divide:84 NumpadMultiply:kp_multiply:85 NumpadSubtract:kp_minus:86 NumpadAdd:kp_plus:87
        NumpadEnter:kp_enter:88 Numpad0:kp_0:98 NumpadDecimal:kp_period:99 ContextMenu:menu:101 NumpadEqual:kp_equals:103
        NumpadComma:kp_comma:133 AudioVolumeUp:volumeup:128 AudioVolumeDown:volumedown:129 AudioVolumeMute:mute:262
        MediaTrackNext:nexttrack:258 MediaTrackPrevious:previoustrack:259 MediaStop:stop:260 MediaPlayPause:playpause:261
        ControlLeft:leftctrl:224 ShiftLeft:leftshift:225 AltLeft:leftalt:226 MetaLeft:leftmeta:227
        ControlRight:rightctrl:228 ShiftRight:rightshift:229 AltRight:rightalt:230 MetaRight:rightmeta:231
        ${Array.from({ length: 24 }, (_, i) => `F${i + 1}::${i < 12 ? 58 + i : 92 + i}`).join(" ")}
        ${Array.from({ length: 9 }, (_, i) => `Numpad${i + 1}:kp_${i + 1}:${89 + i}`).join(" ")}`);
    const PUNCTUATION = Object.fromEntries(Object.values(KEYS).filter(({ symbol }) => symbol > 32 && symbol < 127)
        .map((key) => [String.fromCharCode(key.symbol), key]));

    /// Follows the layout of the keyboard like SDL does, and not the position of the key, if it has a symbol grvl knows.
    function translateKey({ key, code }) {
        const symbol = /^[a-z0-9]$/i.test(key) && !code.startsWith("Numpad")
            ? key.toLowerCase()
            : code.match(/^(?:Key|Digit)(.)$/)?.[1].toLowerCase();
        if (symbol) {
            return { id: symbol, symbol: symbol.charCodeAt(0) };
        }
        if (code.startsWith("Numpad")) {
            return (key !== "Enter" && KEYS[key]) || KEYS[code]; // arrows etc., without Num Lock
        }
        return PUNCTUATION[key] ?? KEYS[code];
    }

    // Runs in the JavaScript engine of grvl, so it is ES5
    const PRELUDE = `(0, eval)(${JSON.stringify(`
        var __grvl = {
            global: this,
            calls: [],
            isComponent: function (value) { return value !== null && typeof value === "object" && "ptr" in value; },
            define: function (name) {
                this.global[name] = function () { return __grvl.call(name, Array.prototype.slice.call(arguments)); };
            },
            call: function (name, values) {
                var depth = this.calls.push(values) - 1;
                try {
                    var result = JSON.parse(__grvlCallHost(name, JSON.stringify(values.map(function (value, index) {
                        return __grvl.isComponent(value) ? { $component: [depth, index] } : value;
                    }))));
                } finally {
                    this.calls.pop();
                }
                if (result.error) {
                    throw new Error(result.error);
                }
                return result.value;
            },
            get: function (component, property) {
                if (!component) {
                    throw new Error("No such component");
                }
                var value = component[property];
                return typeof value === "function" ? { $method: true } : this.isComponent(value) ? undefined : value;
            }
        };
        undefined
    `)})`;

    class App {
        #exports;
        #memory;
        #clock;
        #manual;
        #canvas;
        #context;
        #image;
        #functions = new Map();
        #storage = new Map();
        #listeners = new AbortController();
        #loading = new Set();
        #requested = new Set();
        #frame = 0;
        #error = "";
        #onLog;

        /// How long the last iteration of the main loop took, in milliseconds.
        frameTime = 0;

        async start({ canvas, width, height, src = "gui.xml", xml, fonts = {}, images = {}, functions = {}, manual = false,
                      date, onLog, wasm = scriptUrl ? new URL("grvl.wasm", scriptUrl).href : "grvl.wasm" }) {
            this.#canvas = typeof canvas === "string" ? document.querySelector(canvas) : canvas;
            if (!this.#canvas) {
                throw new Error(`No canvas: ${canvas}`);
            }
            width = this.#canvas.width = width ?? this.#canvas.width;
            height = this.#canvas.height = height ?? this.#canvas.height;
            this.#context = this.#canvas.getContext("2d", { alpha: false });
            this.#manual = manual;
            this.#clock = createClock(manual, date);
            this.#onLog = onLog ?? ((level, message) => console[["debug", "log", "warn", "error"][level]](`grvl: ${message}`));

            const directory = directoryOf(src);
            const main = src.slice(directory.length);
            const fontPath = ({ src: font }) => (/^[a-z]+:/i.test(font) ? `fonts/${hash(font)}` : join("", font));
            const [module] = await Promise.all([
                compile("grvl.wasm" in files ? "grvl.wasm" : wasm),
                loadTree(this.#storage, directory, main, xml),
                ...Array.from(new Map(Object.values(fonts).map((font) => [fontPath(font), font.src])),
                    async ([path, font]) => this.#storage.set(path, await load(join(directory, font)))),
            ]);

            await this.#instantiate(module, (name) => this.#loadImage(name, directory, images[name] ?? `images/${name}.png`));
            this.#exports.init(width, height);
            this.#evaluate(PRELUDE);

            for (const [name, font] of Object.entries(fonts)) {
                const [contrast, gamma] = font.gamma ?? [0, 0];
                this.#call("addFont", name, fontPath(font), font.unit === "em" ? -font.size : font.size, contrast, gamma);
            }
            for (const [name, callback] of Object.entries(functions)) {
                this.define(name, callback);
            }

            this.#error = "";
            if (this.#call("build", main) !== 0) {
                throw new Error(`Cannot build ${src}: ${this.#error}`);
            }
            while (this.#loading.size) {
                await Promise.all(this.#loading);
            }

            this.#listen();
            if (!manual) {
                const tick = () => {
                    this.#render();
                    this.#frame = requestAnimationFrame(tick);
                };
                tick();
            }
            return this;
        }

        async #instantiate(module, loadImage) {
            const log = (level, message) => {
                if (level === 3) {
                    this.#error = message;
                }
                this.#onLog(level, message);
            };
            const imports = {
                grvl: {
                    log: (level, message) => log(level, this.#read(message)),
                    loadImage: (name) => loadImage(this.#read(name)),
                    call: (name, parameters) => this.#write(JSON.stringify(this.#callBack(this.#read(name), this.#read(parameters)))),
                    timezone: (time) => new Date(time * 1000).getTimezoneOffset() * -60,
                },
                wasi_snapshot_preview1: createWasi(this.#storage, this.#clock, () => this.#memory, log),
            };
            for (const { module: from, name } of WebAssembly.Module.imports(module)) {
                imports[from][name] ??= () => ENOSYS;
            }
            this.#exports = (await WebAssembly.instantiate(module, imports)).exports;
            this.#memory = this.#exports.memory;
            this.#exports._initialize();
        }

        #loadImage(name, directory, path) {
            if (this.#requested.has(name)) {
                return;
            }
            this.#requested.add(name);
            const loading = load(join(directory, path))
                .then((data) => {
                    const file = `images/${hash(path)}`;
                    this.#storage.set(file, data);
                    this.#call("addImage", name, file);
                    this.#storage.delete(file);
                })
                .catch((error) => this.#onLog(3, error.message))
                .finally(() => this.#loading.delete(loading));
            this.#loading.add(loading);
        }

        #read(pointer) {
            const memory = new Uint8Array(this.#memory.buffer);
            return decoder.decode(memory.subarray(pointer, memory.indexOf(0, pointer)));
        }

        #write(text) {
            const bytes = encoder.encode(text);
            const pointer = this.#exports.malloc(bytes.length + 1);
            const memory = new Uint8Array(this.#memory.buffer, pointer, bytes.length + 1);
            memory.set(bytes);
            memory[bytes.length] = 0;
            return pointer;
        }

        /// Calls an export, with the strings copied for the time of the call.
        #call(name, ...parameters) {
            const strings = [];
            try {
                return this.#exports[name](...parameters.map((value) => {
                    if (typeof value !== "string") {
                        return value;
                    }
                    strings.push(this.#write(value));
                    return strings.at(-1);
                }));
            } finally {
                strings.forEach((pointer) => this.#exports.free(pointer));
            }
        }

        #evaluate(expression) {
            const result = this.#read(this.#call("evaluate", `JSON.stringify(${expression})`));
            if (result[0] === "!") {
                throw new Error(result.slice(1));
            }
            return result === "=undefined" ? undefined : JSON.parse(result.slice(1));
        }

        /// A function of the page is called from grvl. Exceptions can't pass through WebAssembly, so they go as data.
        #callBack(name, parameters) {
            try {
                const value = this.#functions.get(name).apply(this, JSON.parse(parameters).map((parameter) => (
                    parameter?.$component ? this.#component(`__grvl.calls[${parameter.$component.join("][")}]`) : parameter)));
                if (typeof value?.then === "function") {
                    Promise.resolve(value).catch((error) => console.error(error));
                    return {};
                }
                return { value };
            } catch (error) {
                console.error(error);
                return { error: String(error?.message ?? error) };
            }
        }

        /// An object with the properties and functions that a component has in the JavaScript of grvl.
        #component(expression) {
            return new Proxy({}, {
                get: (target, property) => {
                    if (property === EXPRESSION) {
                        return expression;
                    }
                    if (typeof property === "symbol" || property === "then") {
                        return undefined;
                    }
                    const name = JSON.stringify(property);
                    const value = this.#evaluate(`__grvl.get(${expression}, ${name})`);
                    return value?.$method
                        ? (...parameters) => this.#evaluate(`${expression}[${name}](${parameters.map(literal)})`)
                        : value;
                },
                set: (target, property, value) => {
                    this.#evaluate(`(${expression}[${JSON.stringify(property)}] = ${literal(value)}, undefined)`);
                    return true;
                },
            });
        }

        #render() {
            const start = performance.now();
            const rows = this.#exports.frame();
            if (rows !== 0) {
                this.#show(rows);
            }
            this.frameTime = performance.now() - start;
        }

        #show(rows) {
            const { width, height } = this.#canvas;
            if (this.#image?.data.buffer !== this.#memory.buffer) { // a new one each time the memory grows
                this.#image = new ImageData(
                    new Uint8ClampedArray(this.#memory.buffer, this.#exports.pixels(), width * height * 4), width, height);
            }
            const start = rows & 0xFFFF;
            this.#context.putImageData(this.#image, 0, 0, 0, start, width, (rows >>> 16) - start);
        }

        #listen() {
            const canvas = this.#canvas;
            const on = (type, listener) => canvas.addEventListener(type, listener, { signal: this.#listeners.signal, passive: false });
            const position = (event) => {
                const box = canvas.getBoundingClientRect();
                return [
                    Math.floor((event.clientX - box.left) * canvas.width / box.width),
                    Math.floor((event.clientY - box.top) * canvas.height / box.height),
                ];
            };
            const pressed = new Map();
            let touched = false;

            canvas.style.touchAction = "none";
            if (canvas.tabIndex < 0) {
                canvas.tabIndex = 0;
            }

            on("pointerdown", (event) => {
                if (!event.isPrimary) {
                    return;
                }
                canvas.setPointerCapture(event.pointerId);
                if (event.button === 0) {
                    touched = true;
                    this.#exports.touch(true, ...position(event));
                }
            });
            // After the first one, pressing and releasing other buttons are also moves
            on("pointermove", (event) => {
                if (!event.isPrimary) {
                    return;
                }
                if (event.pointerType !== "touch") {
                    this.#exports.pointerMove(...position(event));
                }
                if (touched) {
                    touched = (event.buttons & 1) !== 0;
                    this.#exports.touch(touched, ...position(event));
                }
            });
            const release = (event) => {
                if (event.isPrimary && touched) {
                    touched = false;
                    this.#exports.touch(false, ...position(event));
                }
            };
            on("pointerup", release);
            on("pointercancel", release);
            on("pointerleave", (event) => event.pointerType !== "touch" && this.#exports.pointerLeave());
            for (const type of ["mousedown", "mouseup"]) {
                on(type, (event) => event.button !== 0 && event.button < 3
                    && this.#exports.pointerButton(event.button === 2, type === "mousedown", ...position(event)));
            }
            on("contextmenu", (event) => event.preventDefault());
            on("wheel", (event) => {
                event.preventDefault();
                const notch = [100, 3, 1][event.deltaMode];
                this.#exports.wheel(event.deltaX / notch, event.deltaY / notch, ...position(event));
            });

            on("keydown", (event) => {
                const shortcut = event.ctrlKey || event.metaKey;
                const key = pressed.get(event.code) ?? translateKey(event);
                if (key) {
                    pressed.set(event.code, key);
                    this.#call("key", true, key.symbol, key.id);
                }
                if ([...event.key].length === 1 && (!shortcut || event.getModifierState("AltGraph"))) {
                    this.#call("text", event.key);
                }
                if (!shortcut && !event.altKey && !/^F\d/.test(event.key)) {
                    event.preventDefault(); // Tab, space, arrows...
                }
            });
            const releaseKey = (code) => {
                const key = pressed.get(code);
                if (pressed.delete(code)) {
                    this.#call("key", false, key.symbol, key.id);
                }
            };
            on("keyup", (event) => releaseKey(event.code));
            on("blur", () => [...pressed.keys()].forEach(releaseKey));
        }

        /// @return Component with this id, on the active screen. It is looked up at each use.
        get(id) {
            return this.#component(`GetElementById(${literal(id)})`);
        }

        /// Runs code in the JavaScript engine of grvl.
        eval(code) {
            return this.#evaluate(`(0, eval)(${literal(code)})`);
        }

        /// Calls a global function of the scripts of grvl.
        call(name, ...parameters) {
            return this.#evaluate(`${name}(${parameters.map(literal)})`);
        }

        /// Makes a function of the page callable from the XML and the scripts of grvl.
        define(name, callback) {
            this.#functions.set(name, callback);
            this.#evaluate(`__grvl.define(${literal(name)})`);
        }

        /// Adds or replaces an image: encoded bytes of a file, e.g. of a PNG.
        setImage(name, data) {
            this.#requested.add(name);
            this.#storage.set("images/set", new Uint8Array(data));
            this.#call("addImage", name, "images/set");
            this.#storage.delete("images/set");
        }

        /// With the "manual" option: moves the time and draws a frame.
        step(milliseconds = 16) {
            if (!this.#manual) {
                throw new Error("step() needs the option manual: true");
            }
            this.#clock.time += milliseconds;
            this.#render();
        }

        /// Shows how long the frames take: 0 - no, 1 - short, 2 - all.
        set overlay(level) {
            this.#exports.overlay(level);
        }

        stop() {
            cancelAnimationFrame(this.#frame);
            this.#listeners.abort();
        }
    }

    const EXPRESSION = Symbol("expression");

    /// A value as JavaScript source, also for ES5 which has two more line ends
    const literal = (value) => value?.[EXPRESSION]
        ?? String(JSON.stringify(value)).replace(/[\u2028\u2029]/g, (c) => `\\u${c.charCodeAt(0).toString(16)}`);

    /// Short name for a URL, with the extension that tells grvl the type of the file
    function hash(url) {
        let value = 5381;
        for (let i = 0; i < url.length; ++i) {
            value = (Math.imul(value, 33) ^ url.charCodeAt(i)) >>> 0;
        }
        return `${value.toString(36)}-${url.length}${url.match(/\.[a-z]+(\.gz)?$/i)?.[0] ?? ""}`;
    }

    return {
        files,
        /// Starts a GUI on a canvas. @return Promise of an App.
        run: (options) => new App().start(options),
    };
})();
