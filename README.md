# grvl - Graphics Rendering Visual Library

Copyright (c) 2015 - 2027 [Antmicro](https://www.antmicro.com)

<picture>
  <!-- User prefers light mode: -->
  <source srcset="images/grvl_logo_black.png" media="(prefers-color-scheme: light)"/>

  <!-- User prefers dark mode: -->
  <source srcset="images/grvl_logo_white.png"  media="(prefers-color-scheme: dark)"/>

  <!-- User has no color preference: -->
  <img src="images/grvl_logo_black.png"/>
</picture>

Graphics Rendering Visual Library (grvl) is an open source library for creating rich, modern, animated graphical user interfaces, developed for use on constrained devices like MCUs.

Grvl is designed to be portable, currently supporting standalone [Simple DirectMedia Layer](https://github.com/libsdl-org/SDL) (SDL) based applications, [Zephyr RTOS](https://zephyrproject.org/) and web browsers.

With its collection of built-in widgets, XML-based config and support for reconfiguration in runtime, grvl was created with ease of use for both designers and developers in mind.

![Grvl Preview](./images/grvl-mocks.png)

## Features

* A sizable collection of widgets to build your UIs from:
    * View widgets: GridView, ListView, CustomView, Panel
    * Buttons: Button, SwitchButton, Slider
    * Progress bars: ProgressBar, CircleProgessBar
    * Other: Clock, Image, Label
* Designer-friendly, XML-based configuration and view description
    * Supports reconfiguration of the UI in runtime
* Small memory footprint allowing running GRVL on constrained devices
* Easily portable

## Quick start

### Standalone

Build using CMake:
```sh
cmake -B build .
cmake --build build/ --target grvl
```
### Zephyr

Pull the source code (e.g. using `west`) and add the following in your `CMakeLists.txt` file:

```cmake
set(GRVL_ZEPHYR ON)
add_subdirectory(<grvl_path>)
    ...
target_link_libraries(app PRIVATE grvl)
```

### Web

Build with [wasi-sdk](https://github.com/WebAssembly/wasi-sdk/releases):

```sh
cmake -B build-web -DGRVL_WEB=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=<wasi-sdk>/share/cmake/wasi-sdk-p1.cmake
cmake --build build-web
```

Then make a page next to `grvl.js` and `grvl.wasm` from `build-web/web`:

```html
<canvas id="screen" width="800" height="480"></canvas>
<script src="grvl.js"></script>
<script>
    grvl.run({ canvas: "#screen", src: "gui.xml", fonts: { normal: { src: "fonts/Roboto.ttf", size: 20 } } });
</script>
```

See [the documentation](docs/src/web.md) for the rest of its JavaScript API.

## Sample

Sample application using grvl with Zephyr is available [here](https://github.com/antmicro/grvl-zephyr-calendar-demo).

## Testing

grvl contains both test samples (complete executables using grvl located in the `./samples` directory) as well as standard tests with assertions.
To run a sample use the `./samples/sample.sh` script, to learn more use `./samples/sample.sh --help`.

To run the tests run those commands:
```sh
cmake -B build
cmake --build build --target tests
./build/test/tests
```
