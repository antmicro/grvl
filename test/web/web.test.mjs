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

// Tests of the web backend, without a browser: node --test test/web/web.test.mjs
// GRVL_WEB_DIR is the directory with grvl.wasm, by default build-web/web.

import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { test } from "node:test";
import { fileURLToPath } from "node:url";
import { gzipSync } from "node:zlib";

const root = join(dirname(fileURLToPath(import.meta.url)), "../..");
const built = process.env.GRVL_WEB_DIR ?? join(root, "build-web/web");

await import(join(root, "web/grvl.js"));
const pack = (data) => gzipSync(data).toString("base64");
grvl.files["grvl.wasm"] = pack(readFileSync(join(built, "grvl.wasm")));
grvl.files["font.ttf"] = pack(readFileSync(join(root, "samples/greeter/romfs/fonts/inter-regular.ttf")));

globalThis.ImageData = class {
    constructor(data, width, height) {
        Object.assign(this, { data, width, height });
    }
};
globalThis.cancelAnimationFrame = () => {};

/// As much of a canvas as grvl.js needs
class FakeCanvas {
    listeners = {};
    style = {};
    tabIndex = -1;
    rows = [];

    getContext() {
        return {
            putImageData: (image, x, y, dirtyX, dirtyY, dirtyWidth, dirtyHeight) => {
                this.image = image;
                this.rows.push([dirtyY, dirtyHeight]);
            },
        };
    }

    addEventListener(type, listener) {
        this.listeners[type] = listener;
    }

    setPointerCapture() {}

    getBoundingClientRect() {
        return { left: 0, top: 0, width: this.width, height: this.height };
    }

    /// @return [red, green, blue, alpha]
    pixel(x, y) {
        return [...this.image.data.subarray((y * this.width + x) * 4, (y * this.width + x) * 4 + 4)];
    }

    send(type, event) {
        this.listeners[type]({
            isPrimary: true, pointerId: 1, pointerType: "mouse", button: 0, buttons: 0, clientX: 0, clientY: 0,
            preventDefault() {}, getModifierState: () => false, ...event,
        });
    }

    click(x, y) {
        this.send("pointerdown", { clientX: x, clientY: y, buttons: 1 });
        this.send("pointerup", { clientX: x, clientY: y });
    }
}

async function run(body, options = {}) {
    const canvas = new FakeCanvas();
    const errors = [];
    const app = await grvl.run({
        canvas,
        width: 101, // not a multiple of four, for the SIMD loops
        height: 80,
        xml: `<doc>${body}</doc>`,
        fonts: { normal: { src: "font.ttf", size: 14 } },
        manual: true,
        onLog: (level, message) => level === 3 && errors.push(message),
        ...options,
    });
    app.step();
    return { app, canvas, errors };
}

test("draws in the colors of the canvas, and only the rows that changed", async () => {
    const { app, canvas } = await run(`<customView id="start" backgroundColor="#FF102030">
        <Division id="box" x="10" y="20" width="33" height="5" backgroundColor="#80FFFFFF"/>
    </customView>`);

    assert.deepEqual(canvas.pixel(0, 0), [0x10, 0x20, 0x30, 0xFF]);
    assert.deepEqual(canvas.pixel(100, 79), [0x10, 0x20, 0x30, 0xFF]);
    // like Blend(): (255 * 128 + background * 127) / 255
    for (const x of [10, 41, 42]) {
        assert.deepEqual(canvas.pixel(x, 20), [0x87, 0x8F, 0x97, 0xFF]);
    }
    assert.deepEqual(canvas.pixel(43, 20), [0x10, 0x20, 0x30, 0xFF]);

    canvas.rows = [];
    app.step();
    assert.deepEqual(canvas.rows, []);

    app.get("box").backgroundColor = 0xFFFF0000;
    app.step();
    assert.deepEqual(canvas.rows, [[20, 5]]);
    assert.deepEqual(canvas.pixel(10, 20), [0xFF, 0, 0, 0xFF]);
});

test("XML and scripts call functions of the page", async () => {
    const calls = [];
    const { app, canvas, errors } = await run(`
        <script>function Double(value) { return Twice(value, ["å", null]); }</script>
        <customView id="start">
            <Button id="ok" x="0" y="0" width="50" height="40" text="OK" onClick="Pressed('a', 'b')"/>
        </customView>`, {
        functions: {
            Pressed(caller, ...parameters) {
                calls.push([caller.name, ...parameters]);
                caller.text = "Done";
                assert.equal(this.get("ok").text, "Done");
            },
            Twice: (value, rest) => ({ value: value * 2, rest }),
            Fail() { throw new Error("no"); },
        },
    });

    canvas.click(10, 10);
    app.step();
    assert.deepEqual(calls, [["ok", "a", "b"]]);
    assert.deepEqual(app.call("Double", 21), { value: 42, rest: ["å", null] });
    assert.deepEqual(errors, []);
});

test("errors are exceptions, and the GUI goes on after them", async (context) => {
    context.mock.method(console, "error", () => {});
    const { app } = await run(`<customView id="start"/>`, { functions: { Fail() { throw new Error("no"); } } });

    assert.throws(() => app.eval("missing()"), /missing/);
    assert.throws(() => app.get("missing").text, /No such component/);
    assert.throws(() => app.call("Fail"), /no/);
    assert.equal(app.eval("try { Fail(); } catch (error) { error.message; }"), "no");
    assert.equal(app.eval("var two = 2; two + 1"), 3);

    await assert.rejects(run("<customView>"), /Cannot build gui.xml/);
});

test("methods of components can be called", async () => {
    const { app } = await run(`<customView id="start"><Division id="box" x="0" y="0" width="50" height="40"/></customView>`);
    app.get("box").AddMetadata("key", "value");
    assert.equal(app.get("box").GetMetadata("key"), "value");
});

test("pointer, wheel and keys", async () => {
    const { app, canvas } = await run(`
        <script>var log = []; function Note(caller, text) { log.push(text); } function Key(text) { log.push(text); }</script>
        <customView id="start">
            <Division id="box" x="0" y="0" width="50" height="40" onPointerEnter="Note('enter')" onPointerLeave="Note('leave')" onRightClick="Note('right')" onWheel="Note('wheel')"/>
            <TextInput id="name" x="0" y="40" width="100" height="40"/>
            <key id="backspace" onPress="Key('backspace')"/>
            <key id="left" onPress="Key('left')" onRelease="Key('release')"/>
            <key id="a" onPress="Key('a')"/>
        </customView>`);
    const log = () => {
        app.step();
        return app.eval("log.splice(0)");
    };

    canvas.send("pointermove", { clientX: 10, clientY: 10 });
    assert.deepEqual(log(), ["enter"]);
    canvas.send("mousedown", { clientX: 10, clientY: 10, button: 2 });
    canvas.send("mouseup", { clientX: 10, clientY: 10, button: 2 });
    canvas.send("wheel", { clientX: 10, clientY: 10, deltaX: 0, deltaY: 100, deltaMode: 0 });
    assert.deepEqual(log(), ["right", "wheel"]);
    canvas.send("pointerleave", {});
    assert.deepEqual(log(), ["leave"]);

    canvas.click(50, 60);
    app.step();
    for (const key of ["A", "å", "1"]) {
        canvas.send("keydown", { key, code: { A: "KeyA", å: "BracketLeft", 1: "Digit1" }[key] });
        canvas.send("keyup", { key, code: { A: "KeyA", å: "BracketLeft", 1: "Digit1" }[key] });
    }
    assert.deepEqual(log(), ["a"]);
    assert.equal(app.get("name").text, "Aå1");

    // also from the keypad without Num Lock
    for (const code of ["ArrowLeft", "Numpad4"]) {
        canvas.send("keydown", { key: "ArrowLeft", code });
        canvas.send("keyup", { key: "ArrowLeft", code });
    }
    canvas.send("keydown", { key: "Backspace", code: "Backspace" });
    canvas.send("blur", {});
    assert.deepEqual(log(), ["left", "release", "left", "release", "backspace"]);
});

test("step() moves the time of timers", async () => {
    const { app } = await run(`<script>var ticks = 0; setInterval(function () { ++ticks; }, 100);</script><customView id="start"/>`);
    app.step(90);
    assert.equal(app.eval("ticks"), 1);
    app.step(50);
    assert.equal(app.eval("ticks"), 1);
    app.step(60);
    assert.equal(app.eval("ticks"), 2);
});

test("images are loaded when they are used", async () => {
    // 1x1 red PNG
    const png = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4z8AAAAMBAQDJ/pLvAAAAAElFTkSuQmCC", "base64");
    grvl.files["images/red.png"] = pack(png);
    grvl.files["other.png"] = pack(png);
    const { canvas, errors } = await run(`<customView id="start" backgroundColor="#FF000000">
        <Image contentId="red" x="1" y="1"/><Image contentId="named" x="3" y="1"/><Image contentId="lost" x="5" y="1"/>
    </customView>`, { images: { named: "other.png", lost: "data:," } });
    assert.deepEqual(canvas.pixel(1, 1), [0xFF, 0, 0, 0xFF]);
    assert.deepEqual(canvas.pixel(3, 1), [0xFF, 0, 0, 0xFF]);
    assert.deepEqual(canvas.pixel(2, 1), [0, 0, 0, 0xFF]);
    assert.ok(errors.length > 0);
});

test("time is local", async () => {
    const date = new Date(2026, 6, 1, 15, 30);
    const { app } = await run(`<customView id="start"/>`, { date });
    assert.equal(app.eval("var d = new Date(); [d.getDate(), d.getHours(), d.getMinutes()]").join(), "1,15,30");
});

test("the keys have the same names as with SDL", async () => {
    const source = readFileSync(join(root, "src/platform/KeyboardMappings.inc"), "utf8");
    const names = [...source.matchAll(/^GRVL_KEY\((\w+),/gm)].map((match) => match[1]);
    assert.ok(names.length > 100);

    const { app, canvas } = await run(`<script>var log = []; function Note(caller, text) { log.push(text); } function Key(text) { log.push(text); }</script>
        <customView id="start">${names.map((name) => `<key id="${name}" onPress="Key('${name}')"/>`).join("")}</customView>`);
    const codes = [
        ..."abcdefghijklmnopqrstuvwxyz".split("").map((key) => [key, `Key${key.toUpperCase()}`]),
        ..."0123456789".split("").map((key) => [key, `Digit${key}`]),
        ...readFileSync(join(root, "web/grvl.js"), "utf8").match(/addKeys\(0[^]*?previoustrack[^]*?rightmeta/)[0]
            .matchAll(/\b([A-Z]\w+):\w*:\d+/g).map((match) => ["Unidentified", match[1]]),
        ...Array.from({ length: 24 }, (_, i) => ["Unidentified", `F${i + 1}`]),
        ...Array.from({ length: 9 }, (_, i) => [`${i + 1}`, `Numpad${i + 1}`]),
        ["Unidentified", "MetaRight"],
    ];
    for (const [key, code] of codes) {
        canvas.send("keydown", { key, code });
        canvas.send("keyup", { key, code });
        app.step();
    }
    assert.deepEqual(app.eval("log").sort(), [...names].sort());
});
