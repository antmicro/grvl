# JavaScript reference

## JavaScript feature support

The JavaScript engine used in grvl is [duktape](https://github.com/svaarala/duktape). For more information about its capabilities, see [duktape docs](https://github.com/svaarala/duktape?tab=readme-ov-file#introduction).

## How to use JavaScript with grvl?

First, prepare your JavaScript source file:

```javascript
// callbacks.js

var currentDate = null

function ButtonCallback(caller) {
    const buttonId = caller.name
    Print("Button clicked! (" + buttonId + ")")
}

function InitializeApplication() {
    currentDate = new Date()
}
```

Then, include it in your application's XML layout:

```xml
<script src="callbacks.js"></script>
```

You can specify a non-default working directory for JavaScript files with:

```cpp
grvl::JSEngine::SetSourceCodeWorkingDirectory("Scripts/JavaScript/");
```

You can later bind JavaScript functions to GUI components by referencing a function name in callback parameters, e.g. `onClick`. The caller component will be passed in as the first argument:

```xml
<button id="button" x="10" y="140" width="200" height="80" onClick="ButtonCalback" text="I am a button" font="roboto" />
```

JavaScript functions can be also called from any place in code without involving GUI components like this:

```cpp
grvl::JSEngine::MakeJavaScriptFunctionCall("InitializeApplication");
```

## grvl functions available in JavaScript

You can call functions exposed by grvl to control your application from JavaScript. They are divided into two types: globally available functions and GUI component accessors.

### Globally available functions

These functions can be called from any place in JavaScript code:

- `GetElementById(componentID)` - returns component with given ID if found
- `Print(message)` - prints given message
- `ShowPopup(popupID)` - shows popup with given ID if available
- `ClosePopup()` - closes currently shown popup
- `SetActiveScreen(screenID)` - sets screen with given ID as active
- `GetTopPanel()` - returns top panel component
- `GetBottomPanel()` - returns bottom panel component
- `setTimeout(function, milliseconds, ...arguments)` - calls a function once, after the given time, see [below](#timers)
- `setInterval(function, milliseconds, ...arguments)` - calls a function again and again, with the given time between the calls
- `clearTimeout(id)`, `clearInterval(id)` - stops a timer
- `GetPointer()` - returns an object that describes the pointer, see [below](#pointer)
- `SetPalette(paletteID)` - changes the current [palette](xml-reference.md#palette), and with it all the colors that use it
- `GetPalette()` - returns the id of the current palette
- `GetColor(name)` - returns a color of the current palette as a number
- `GetPrefabById(prefabID)` - returns prefab with given ID if available

#### Timers

`setTimeout()` and `setInterval()` work like in a browser. They return the id of the timer, for `clearTimeout()` and `clearInterval()`:

```javascript
function ShowToast(text) {
    var toast = GetElementById("toast");
    toast.text = text;
    toast.visibility = true;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(HideToast, 5000);
}

setInterval(UpdateClock, 1000);
```

The functions are called by the main loop, so never during another callback, and not more often than the main loop runs.
The screen is redrawn after the call, also when it is idle.
The time comes from the `get_timestamp` callback of the platform.

#### Pointer

The object returned by `GetPointer()` has these properties:

- `x`, `y` - position on the display, in pixels
- `wheelX`, `wheelY` - rotation of the wheel in notches, positive to the right and down. They can be fractions, e.g. for a touchpad, and are 0 outside of an `onWheel` callback

In the callback of a [pointer event](xml-reference.md#pointer-events) they describe the pointer at the time of the event.
In other callbacks `x` and `y` are the last known position, so they also work in e.g. `onClick`:

```javascript
function ShowFileMenu(caller) {
    var pointer = GetPointer();
    var menu = GetElementById("menu");
    menu.x = pointer.x;
    menu.y = pointer.y;
    menu.visibility = true;
}
```

### Members

These functions can be used to access GUI component parameters or call their member functions.

#### Properties

The simple parameters of a GUI component can be modified with properties exposed by each component, e.g.:

```javascript
Print(caller.name)
```

will print `caller`'s ID. There are other common properties such as:

- `x`, `y`, `width` and `height` for position and size dimensions respectively
- `foregroundColor` and `backgroundColor` for component's foreground and background color
- `visibility` which determines if a component is visible
- `value` for the value of a `Slider`. A value out of its range is ignored
- `interactive` which determines if a component gets touches and pointer events, or lets them through to what is below it.

Labels and buttons, and the components made from them such as `TextInput` and `ListItem`, also have `text` and `font`, the name of a font. Buttons have `icoFont` too:

```javascript
GetElementById("title").font = "roboto-bold"
```

An unknown name gives the font *normal*, as in XML.

A color can be a number, or the name of a color of the [palette](xml-reference.md#palette) after an `@`.
With a name the color follows the palette from then on, with a number it no longer does:

```javascript
button.textColor = "@accent"
button.textColor = 0xFFFF0000
```

#### Metadata

Each component's metadata can be accessed by calling `AddMetadata(key, value)` or `GetMetadata(key)`:

```javascript
button.AddMetadata("description", "grvl is very cool")
...
const description = button.GetMetadata("description")
```

#### Cloning

GUI components can be cloned inside JavaScript code by calling:

```javascript
const clone = caller.Clone()
container.AddElement(clone)
```

#### Order of components

Components of a container are drawn in the order they were added, so a later one covers an earlier one. To change this, call:

```javascript
component.BringToFront() // above all the others in its container
component.SendToBack()   // below them
```

Touches follow the same order. This is for containers that place their children by `x` and `y`, such as `Division` and `customView`.

### Shadows

Every component has the readable and writable properties `elevation` (0 for no shadow) and `shadowColor`, as in [XML](xml-reference.md#generic-componentcontainer-attributes).

### Component opacity and fade animations

Every component exposes a readable and writable `opacity` property ranging from `0.0` (fully transparent) to `1.0` (fully opaque).

The following methods animate the opacity of a component and its children:

| Method | Description |
| --- | --- |
| `FadeIn(milliseconds[, onEnd][, delay])` | Animates opacity to 1.0. |
| `FadeOut(milliseconds[, onEnd][, delay])` | Animates opacity to 0.0. |
| `FadeTo(opacity, milliseconds[, onEnd][, delay])` | Animates opacity to the specified value. |

The duration and optional delay are expressed in milliseconds. The optional `onEnd` argument is the name of a JavaScript callback invoked with the component when the animation completes.

A new fade replaces the current fade and starts from the current opacity. Assigning the `opacity` property stops any fade in progress.

A fully transparent component is not rendered but remains visible in terms of visibility state and continues to receive input.

#### Example

``` javascript
function ShowBox() {
    var box = GetElementById("box");
    box.opacity = 0.0;
    box.FadeIn(250);
}

function HideBox() {
    GetElementById("box").FadeOut(250, "OnFadeComplete");
}

function OnFadeComplete(component) {
    component.opacity = 0.0;
}
```

A fade can also be started after a delay:

``` javascript
GetElementById("box").FadeIn(250, 100);
```

In this example, the animation starts after 100 milliseconds and lasts 250 milliseconds.

### Dragging

The properties `draggable`, `dragMinX`, `dragMaxX`, `dragMinY` and `dragMaxY` are those of [XML](xml-reference.md#dragging). Assign `null` to a limit to get the default one back.

Assigning `x` or `y` to a component while it is dragged moves it there, and it follows the touch from there on.

### Move animations

`MoveTo(x, y, milliseconds[, onEnd][, delay])` moves a component from where it is to another position. The last arguments are those of the fades.

The properties `x` and `y` change during the move, so the component gets touches where it is seen. Assigning one of them stops the move, and a new move replaces the current one. Like `x` and `y`, it is for containers that place their children by position, such as `Division` and `customView`.

A panel that slides in from below while it fades:

``` javascript
function ShowPanel() {
    var panel = GetElementById("panel");
    panel.visibility = true;
    panel.opacity = 0;
    panel.y = 120;
    panel.FadeIn(200);
    panel.MoveTo(panel.x, 100, 200);
}
```
