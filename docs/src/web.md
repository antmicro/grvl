# Web

The web backend runs grvl in a browser, as WebAssembly. It shows a GUI on a `<canvas>`, from the same XML, scripts, fonts and images that a device uses.
Use it to test and to show a GUI on a computer that has only a browser.

There is no application to write or to compile. A build gives two files for all GUIs:

* `grvl.wasm` - the library
* `grvl.js` - loads it, connects it to a canvas, and has the JavaScript API that is described below

## Build

Get [wasi-sdk](https://github.com/WebAssembly/wasi-sdk/releases) (tested with version 33), then:

```sh
cmake -B build-web -DGRVL_WEB=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=<wasi-sdk>/share/cmake/wasi-sdk-p1.cmake
cmake --build build-web
```

The results are in `build-web/web`:

* `grvl.js` and `grvl.wasm`

## Minimal example

```html
<canvas id="screen" width="800" height="480"></canvas>
<script src="grvl.js"></script>
<script>
    grvl.run({
        canvas: "#screen",
        src: "gui.xml",
        fonts: { normal: { src: "fonts/Roboto.ttf", size: 20 } },
    });
</script>
```

A browser does not let a page load other files from a disk, thus this page needs a server. Any server that sends files is sufficient, and no special headers are necessary:

```sh
python3 -m http.server
```

## One file for a page

`web/pack.py` puts a page and all the files that it uses into one HTML file. This file needs no server and can be sent to other people:

```sh
python3 web/pack.py my-gui/index.html my-gui.html
```

The page must load `grvl.js` with `<script src="...">`, and `grvl.wasm` must be next to `grvl.js`.
The script packs:

* the files that are in the directory of the page
* the files that the XML includes from other directories
* fonts and images from other directories, if their paths are text in a script of the page and are relative to the page, e.g. `src: "../fonts/Roboto.ttf"`

## grvl.run(options)

Starts a GUI. Returns a `Promise` of an [application](#application), which is rejected if a file is missing or if the XML has an error.
More than one GUI can run in a page.

| Option | Description |
| --- | --- |
| `canvas` | The canvas, or a CSS selector of it |
| `width`, `height` | Size of the display in pixels. Defaults to the size of the canvas |
| `src` | Path to the XML file. Defaults to `gui.xml`. All other paths are relative to its directory |
| `xml` | The XML as text, in place of the file |
| `fonts` | The fonts by the names that the XML uses, see [below](#fonts) |
| `images` | Paths to images by the names that the XML uses. Defaults to `images/<name>.png` |
| `functions` | Functions of the page by name, see [below](#functions-of-the-page) |
| `onLog` | `function (level, message)` for the log: 0 - trace, 1 - information, 2 - warning, 3 - error. Defaults to the console |
| `manual` | If `true`, only `step()` draws frames, see [below](#tests). Defaults to `false` |
| `date` | With `manual`: the `Date` at the start. Defaults to now |
| `wasm` | URL of `grvl.wasm`. By default it is next to `grvl.js` |

### Fonts

The properties of a font are the same as the parameters of `TrueTypeFont`:

* `src` - path to a `.ttf`, `.ttf.gz` or `.gbf` file, or a URL
* `size` - in pixels
* `unit` - `"em"` if the size is that of the em, as in CSS. By default it is that of the ascent and the descent together
* `gamma` - `[contrast, gamma]` for `SetTextGamma()`. Not set by default

## Application

| Member | Description |
| --- | --- |
| `get(id)` | Component with this id on the active screen |
| `call(name, ...arguments)` | Calls a function of the scripts of the GUI and returns its result |
| `eval(code)` | Runs code in the JavaScript engine of grvl and returns its result |
| `define(name, function)` | Adds a function of the page, same as the option `functions` |
| `setImage(name, data)` | Adds or replaces an image. The data is the content of an image file |
| `step(milliseconds)` | With `manual`: moves the time and draws a frame. Defaults to 16 |
| `frameTime` | Time that the last iteration of the main loop took, in milliseconds |
| `overlay` | Set it to 1 or 2 to show the performance overlay (short or full), and to 0 to hide it |
| `stop()` | Stops the GUI |

The scripts of a GUI run in Duktape, as on a device, and not in the engine of the browser.
Thus the page and the GUI do not share variables. Arguments and results are copied as JSON, and an exception of one side is thrown on the other.

`get()` returns an object with the [properties and functions of the component](js-reference.md#members):

```javascript
const app = await grvl.run({ canvas: "#screen", src: "gui.xml" });

app.get("title").text = "Hello";
app.get("box").FadeOut(250);
app.call("ShowTemperature", 21.5);
```

The component is found again each time it is used. An error is thrown if it is not on the active screen.
Use `eval()` or a function of the GUI for work with many components at once, because it is faster than many uses of `get()`.

### Functions of the page

The XML and the scripts can call functions of the page as if they were functions of the GUI.
A component in the arguments is the same kind of object that `get()` returns, but use it only until the function returns:

```javascript
grvl.run({
    canvas: "#screen",
    src: "gui.xml",
    functions: {
        Save(caller, name) {
            caller.text = "Saved";
            localStorage.setItem(name, this.get("value").text);
        },
    },
});
```

```xml
<Button id="save" width="100" height="40" text="Save" onClick="Save('volume')"/>
```

Use this also to replace callbacks that an application has in C++.

## Tests

With `manual: true` the time moves only when the page calls `step()`. Thus each run gives the same frames, and a test can compare them with stored images:

```javascript
const app = await grvl.run({ canvas, src: "gui.xml", manual: true, date: new Date(2027, 0, 1, 12, 0) });

canvas.dispatchEvent(new PointerEvent("pointerdown", { clientX: 50, clientY: 20, button: 0, buttons: 1, isPrimary: true }));
for (let i = 0; i < 20; ++i) {
    app.step();
}
const image = canvas.toDataURL();
```

The pixels are drawn by the same code as with `SoftwareCompositor` and `Format::ARGB8888` on other platforms.

The tests of the backend itself run in Node.js (tested with version 22), on the build in `build-web`:

```sh
node --test test/web/web.test.mjs
```

## Input

* The mouse, touch and pen work as on a desktop. The first finger is used, others are ignored.
* The canvas gets the keys while it has the focus. The ids of the keys and the codes for `<keypadMapping>` are those of SDL, see [keypadMapping](xml-reference.md#keypadmapping).
* Text that does not come from a key press is not received. Examples are input methods for Chinese and Japanese, and the on-screen keyboards of phones. Use the [keyboard of grvl](keyboard.md) there.

If CSS gives the canvas another size, the browser scales the image and the positions of the pointer stay correct.

## Limits

* The display can have at most 65535 rows, and it can't be rotated.
* Each image is loaded when a component first uses it. `grvl.run()` waits for those that the XML uses.
* Files are only read, and only those that `grvl.run()` loads. Code in C++ that opens other files does not find them.
