# XML reference

## XML validity

A [schema](../grvl.xsd) is available in grvl along with an example that it validates.
To check the validity, use an external tool, for example `xmllint`.

```sh
$ xmllint --schema <path_to_schema.xsd> <path_to_my_xml_grvl_file.xml>
```

## How to construct a grvl XML document?

First define the root of the document.

```xml
<doc>
    <!-- screens/special components -->
</doc>
```

Then include the screens/special components in the document.

## Expressions

Each attribute value and each text node can hold `${...}` spans.
grvl evaluates the content of a span as a JavaScript expression and puts the
result in its place. The evaluation occurs one time, before any widget is built.

```xml
<button x="${100 + 20}" width="${Math.round(screenWidth / 3)}" text="${screenWidth}x${screenHeight}"/>
```

The expressions use the same Duktape context as the `<script>` elements, thus
they can call the global functions of the GUI. grvl defines `screenWidth` and
`screenHeight` before the evaluation. This makes one template sufficient for
more than one display resolution.

Write `$$` for a dollar sign that is followed by a brace.

### Scripts and defines

A `<script>` element is loaded before anything is expanded, thus a `${...}`
span can call the functions it declares. The same script is what the GUI uses
at run time, so a helper is written once and serves both.

A `<defines>` block holds plain constants. Each `<define>` is evaluated in
document order and can use the names above it, and the block is removed from
the document afterwards.

```xml
<doc>
    <script>
        function px(value) { return Math.round(value * scale); }
    </script>

    <defines>
        <define name="scale" value="screenWidth / 1920"/>
        <define name="gutter" value="Math.round(16 * scale)"/>
    </defines>

    <customView id="home">
        <button id="ok" x="${gutter}" y="${gutter}" width="${px(240)}" height="${px(48)}"/>
    </customView>
</doc>
```

The order inside the document does not matter for a function, because `px()`
reads `scale` when the span calls it, which is after the defines are
evaluated. It does matter for code that runs immediately: a statement at the
top level of a script cannot read a `<define>`, because the scripts run first.

`${...}` is not expanded inside a `<script>` element. A script is JavaScript
already, thus it reads `screenWidth` and the defines as plain variables.

To keep the resolution-dependent values separate from the layout, put the
`<defines>` block in its own file and include it:

```xml
<doc xmlns:xi="http://www.w3.org/2001/XInclude">
    <xi:include href="metrics-1920.xml"/>
    <!-- the layout -->
</doc>
```

### Operators and quotation marks

Write the expression in plain JavaScript. grvl escapes the XML special
characters inside a span before the parse, thus `>`, `<`, `&&` and the
quotation marks are permitted with no entity:

```text
<label text="${screenWidth > 1280 ? "wide" : "narrow"}"/>
```

An XML entity inside a span is **not** decoded first. Write `>`, not `&gt;`.

### Limits

* The engine is Duktape, thus the language is ECMAScript 5.1. There are no
  arrow functions, no `let` and no template literals.
* A regular expression literal in a span is not supported, because the span
  scanner cannot tell it from a division. Use `new RegExp("...")`.
* The expressions share one global object and run in document order. Thus an
  expression that has a side effect changes the result of the expressions
  below it.
* A span in a comment, a CDATA section or a processing instruction is not
  expanded.

## Generic component/container attributes

Each component has the following attributes:

* id
* x (absolute, in pixels)
* y (absolute, in pixels)
* width
* height
* visible (true/false)
* interactive (true/false) - whether the component and its children get touches and [pointer events](#pointer-events). If false, what is below gets them. Defaults to true.
* foregroundColor
* activeForegroundColor
* backgroundColor
* activeBackgroundColor
* borderColor
* activeBorderColor
* borderType (one of: none, box, top, right, bottom, left)
* borderArcRadius
* elevation - how high the component is above what is under it, which gives it a shadow. Defaults to 0, for none. Material Design uses 1 for a card and 3 to 5 for menus and dialogs. The shadow is around the component and follows its `borderArcRadius` (with `borderType="box"`), a container clips that of its children to its own area.
* shadowColor - defaults to black
* opacity - opacity of the component and its children, ranging from 0.0 (fully transparent) to 1.0 (fully opaque). Defaults to 1.0. Setting opacity to 0.0 does not remove component or disable input handling.
* onClick (callback)
* onPress (callback)
* onRelease (callback)
* onPointerEnter, onPointerLeave, onPointerMove, onRightClick, onMiddleClick, onWheel (callbacks, see [Pointer events](#pointer-events))

Containers can also be specified as `selection`, which makes it a single-choice container, meaning that only one child component can be active and will remain active until another component from that container is activated.

Where a container has no child, touches and pointer events go through it to what is below. With `blocksTouch="true"` it keeps them, for example for a menu or a dialog over other components. From JavaScript it is the property `blocksTouch`. Scroll views, such as `ListView`, always get the touches of their area.

### Dragging

A component with `draggable="true"` follows a touch that starts on it, or the left button of a mouse:

```xml
<division id="window" x="40" y="40" width="300" height="200" blocksTouch="true" draggable="true" onDragEnd="SaveLayout">
    <label x="10" width="200" height="32" text="Notes" interactive="false" />
    <button x="268" width="32" height="32" text="x" onClick="CloseWindow" />
    <division id="content" y="32" width="300" height="168" blocksTouch="true" />
</division>
```

A container is dragged by the parts where no child takes the touch: here by the label, but not by the button or the content. What was dragged gets no click.

* draggable (true/false)
* dragMinX, dragMaxX, dragMinY, dragMaxY - limits of `x` and `y`. By default the component stays inside of its container. One that is larger than its container can be panned, until its edge is at that of the container. Set the same minimum and maximum of an axis to drag only along the other one.
* onDragStart, onDrag, onDragEnd (callbacks)

It is for containers that place their children by position, such as `Division` and `customView`. Scroll views and custom views can not be dragged themselves. In a scroll view, set the limits of the y axis, as the view can be scrolled.

### Content of a button

A `Button` has one text and one image. For more, put other components on top of it.
They would take the touches meant for the button, so make them not interactive:

```xml
<Division id="file" width="240" height="40">
    <Button id="open" width="240" height="40" onClick="OpenFile" />
    <Label id="name" x="40" width="120" height="40" text="notes.txt" alignment="Left" interactive="false" />
    <Label id="size" x="160" width="70" height="40" text="4 KB" alignment="Right" interactive="false" />
</Division>
```

### Pointer events

A mouse can do more than a touch. Each component and screen can have these callbacks:

| Attribute | Triggered when |
| --- | --- |
| onPointerEnter | the pointer gets over the component |
| onPointerLeave | the pointer is no longer over the component, also when something else covers it, it gets hidden, or the pointer leaves the window |
| onPointerMove | the pointer moves over the component |
| onRightClick | the right button is pressed and released over the component |
| onMiddleClick | the middle button is pressed and released over the component |
| onWheel | the wheel is rotated, or a touchpad scrolled, over the component |

The left button acts as a touch: use onClick, onPress and onRelease for it.

onPointerEnter and onPointerLeave are triggered for the topmost component under the pointer and for all the containers it is in.
The other callbacks are triggered once, for the innermost of these components that has the callback.
Thus one onRightClick on a container serves all of its children.

What is under the pointer is found like for a touch.
In particular, a container without a child under the pointer lets the pointer through to what is below it, unless the container has any of these callbacks.
An open popup hides everything else from the pointer.

The wheel scrolls a ScrollPanel, ListView or GridView with scrolling enabled without any callback.
An onWheel callback of the view itself, or of a component in it, replaces this.
At the end of its content the view leaves the wheel to the containers it is in.

To get the position of the pointer and the rotation of the wheel, call `GetPointer()` in the callback, see the [JavaScript reference](js-reference).

```xml
<Division id="file" x="0" y="0" width="200" height="40" onPointerEnter="Highlight" onPointerLeave="RemoveHighlight" onRightClick="ShowFileMenu">
    <Label id="name" x="0" y="0" width="200" height="40" text="notes.txt" font="roboto" />
</Division>
```

These callbacks need a platform that supports a mouse.
An application that passes its input to grvl itself has to call `ProcessPointerMotion()`, `ProcessPointerLeave()`, `ProcessPointerButton()` and `ProcessPointerWheel()` of `Manager`, next to `ProcessTouchPoint()`.

## Generic screen attributes

Each screen is a container, so it has all of the attributes from the [previous section](#generic-component-container-attributes) as well as:

* onSlideToLeft (callback)
* onSlideToRight (callback)
* onLongPress (callback)
* onLongPressRepeat(callback)
* collection (string)
* globalPanelVisible (true/false)

It can also contain `<key>` that can have the following attributes:

* id
* onPress
* onLongPress (callback)
* onLongPressRepeat(callback)
* onRelease

## Special attributes

### Colors

Uses the `#aarrggbb` format color, or `@name` for a color of the current [palette](#palette). The alpha (`aa`) applies to text and icons too: `#80ffffff` is half transparent, and `#00ffffff` or `#ffffff` is not visible.

### Alignment

One of: `Center`, `Left`, `Right`.

### Border type

One of: `none`, `box`, `top`, `right`, `bottom`, `left`.

## List of components/containers

### Label

#### Attributes

* text
* font
* textColor
* alignment
* wrapping
* lineHeight - distance between the baselines of lines in pixels, by default twice the height of the font

#### Example

```xml
<label id="popup_label" font="roboto-medium" x="0" y="100" width="300" height="50" text="This is a label." />
```

### Button

#### Attributes

* text
* font
* image
* textColor
* activeTextColor
* icoChar
* icoFont
* icoColor
* rippleColor - color of a ripple that grows from the point where the button is pressed. Transparent by default, for none
* hoverColor - tint while the pointer is over the button. Transparent by default
* alignment
* contentLayout
* imageTextGap
* padding
* onLongPress
* onLongPressRepeat

#### Example

```xml
<button id="close_popup_btn" x="100" y="10" width="100" height="50" backgroundColor="#ffffffff" textColor="#ff0000ff" activeTextColor="#ffff00ff" onClick="ClosePopup" text="Close" font="roboto-medium" />
```

With the press feedback of Material Design. The ripple and the tint are over the text, so make them translucent.
A `SwitchButton` with an indicator has neither:

```xml
<button width="100" height="40" text="Save" borderType="box" borderArcRadius="20" backgroundColor="#ff0b57d0" rippleColor="#30ffffff" hoverColor="#18ffffff" />
```

### Clock

#### Attributes

* font
* alignment
* onRelease (callback)
* foregroundColor
* format (strftime syntax)

#### Example

```xml
<clock id="test_clock" x="150" y="10" width="100" height="100" font="roboto-medium" foregroundColor="#fffff000" format="%a %b %d %l:%M" />
```

### Slider

#### Attributes

* frameColor
* selectedFrameColor
* barColor
* activeBarColor
* activeScrollColor
* maxValue
* minValue
* keepBoundaries
* wheelStep - change of the value for a step of the mouse wheel, rotating it up gives more. By default 0: the slider does not take the wheel, so a view around it scrolls
* type - Continuous (default), Discrete (divided into steps - see division), List (list indices)
* division
* font
* image
* onValueChange

#### Example

```xml
<slider id="vertical_slider" x="300" y="10" width="20" height="100" scrollColor="#ffff0000" activeBarColor="#ff00ff00" />
```

### ListItem

#### Attributes

* text
* font
* description
* descriptionFont
* ActiveTextColor
* descriptionColor
* activeDescriptionColor
* image
* additionalImage
* roundingImage
* onLongPress
* onLongPressRepeat
* type (one of: StdListField, LeftArrowField, RightArrowField, EmptyField, Dots, DoubleImageField, AlarmField)

#### Example

```xml
<ListItem backgroundColor="#ffff0000" id="item_1" height="50" type="StdListField" text="first" textColor="#ffffffff" font="roboto-medium" />
```

### ProgressBar

#### Attributes

* progressBarColor
* transitionTime - time in milliseconds over which the displayed progress changes to the new value. Defaults to 0 (immediate update).

#### Example

```xml
<ProgressBar id="progress_bar" x="90" y="60" width="50" height="10" progressBarColor="#ffffff00" />
```

### CircleProgressBar

#### Attributes

* progressBarColor
* startColor
* endColor
* startAngle
* endAngle
* radius
* thickness
* roundedEnds - makes the ends of the ring and of the progress round. Defaults to false
* staticGradient
* transitionTime

#### Example

```xml
<CircleProgressBar id="circle_progress_bar" x="175" y="120" width="50" height="50" radius="20" thickness="5" startColor="#fffcba03" endColor="#ffa903fc" />
```

(switch-button)=
### SwitchButton

#### Attributes

Derives all attributes from `Button` with the addition of:

* onSwitchON - callback executed when switching to active state
* onSwitchOFF - callback executed when switching to inactive state
* stateIndicatorWidth/stateIndicatorHeight - size dimensions of state indicator
* stateIndicatorArcRadius - arc radius of state indicator
* transitionTime - time in milliseconds over which the state indicator slides to the other side when the state changes, its colors changing along (default 0: at once; not for a switch drawn with an image)
* showStateIndicator - defaults to true; set to false for a toggle using the standard Button renderer and click handling (no slide gesture)
* state - initial ON/OFF state (default false)
* switchOnBackgroundColor, switchOnTextColor, switchOnIcoColor - latched ON colors in toggle mode; default to the corresponding active colors if omitted

In toggle mode, the normal Button layout and image attributes apply, including
`alignment`, `contentLayout`, `imageTextGap`, `padding`, and explicit image positions.
Images are drawn as ordinary Button images, without switching their frame on toggle.
The normal active colors are used while pressed; otherwise the colors follow the
ON/OFF state, also when the button is focused. Focus is shown with
`activeBorderColor` instead, so give the toggle a border to make its focus visible.
The three switchOn colors and `switchState` are also accessible in JavaScript.

#### Example

```xml
<SwitchButton id="test_switch" x="0" y="60" width="80" height="50" stateIndicatorArcRadius="5" stateIndicatorWidth="20" stateIndicatorHeight="20" foregroundColor="#fffcba03" backgroundColor="#ffffffff" font="roboto" onSwitchON="SwitchCallback" onSwitchOFF="SwitchCallback" />
```

For a toggle with an inline image and label:

```xml
<SwitchButton id="wifi" x="0" y="0" width="180" height="48"
    showStateIndicator="false" state="false"
    image="wifi" text="Wi-Fi" font="normal"
    contentLayout="Inline" alignment="Left" padding="12" imageTextGap="8"
    backgroundColor="#FF303030" activeBackgroundColor="#FF505050"
    switchOnBackgroundColor="#FF3070D0"
    borderType="box" borderColor="#FF303030" activeBorderColor="#FFFFFFFF"
    onSwitchON="EnableWifi" onSwitchOFF="DisableWifi" />
```

### Checkbox

#### Attributes

Derives all attributes from [SwitchButton](#switch-button), but renders its state indicator from width and height size dimensions, instead of state indicator parameters.

#### Example

```xml
<Checkbox id="active" x="0" y="0" width="18" height="18" backgroundColor="#FFAAAAAA" activeBackgroundColor="#FFFFFFFF" onClick="NotifyAboutStateChange" />
```

### Image

#### Attributes

* contentId
* animationEnabled - enables playback of animated images (default true).
* animationLoop - enables animation looping. If false, playback stops on the last frame (default true).

#### Example

```xml
<image contentId="minus" x="253" y="131" />
```

### GridRow

#### Example

```
<GridRow id="row_1" backgroundColor="#ffff0000">
        <button id="row_1_btn_1" text="1" font="roboto-medium" width="50" height="50" backgroundColor="#ff00ffff" />
        <button id="row_1_btn_2" text="2" font="roboto-medium" width="50" height="50" backgroundColor="#ffff00ff" />
</GridRow>
```

### Division

Component designed to be used as a container for other components, with the purpose of making XML layout clean and well-organized. It has a similar purpose to HTML's `div`.

#### Example

```xml
<Division x="0" y="0" width="128" height="32" backgroundColor="#FF0E0F10" >
    <Button id="first" text="First" x="0" y="0" width="32" height="32" font="roboto" backgroundColor="#FF0E0F10" textColor="#FF9EA2A6" />
    <Button id="second" text="Second" x="42" y="0" width="32" height="32" font="roboto" backgroundColor="#FF0E0F10" textColor="#FF9EA2A6" />
    <Button id="third" text="Third" x="86" y="0" width="32" height="32" font="roboto" backgroundColor="#FF0E0F10" textColor="#FF9EA2A6" />
</Division>
```

### Separator

Used for horizontal separation of content.

#### Example

```xml
<Separator id="separator" x="0" y="20" width="128" foregroundColor="#FF2E2E2E" />
```

### TextInput

A single-line text field. The keyboard is shown when the field is clicked.

#### Attributes

* text
* basicText (placeholder, shown while the field is empty)
* font
* textColor
* activeTextColor
* type (`text` or `password`)
* cursor (`true`/`false`, default `false`)
* cursorColor (default: the value of `textColor`)
* cursorBlink (`true`/`false`, default `true`)
* autoFocus (`true`/`false`, default `false`)
* onTextInput
* onSubmit

The caret is a one-pixel line drawn after the typed text. The gap between the
text and the caret, and the height the caret adds above and below the font,
are both a quarter of the font height, with a minimum of one pixel. Thus an 8
pixel font gets a gap of 2 and a caret of 12, and a 26 pixel font gets a gap
of 6 and a caret of 38.

It appears only while the field has focus. A placeholder does not move it, so
an empty field shows the caret at the left edge. When the text is wider than
the field, the caret stops at the right edge.

The caret blinks every 500 ms. Typing restarts the cycle, so the caret is lit
while the user types. Blinking asks for a new frame on every draw, which
defeats the idle throttle of `SetIdleThrottle()`. Set `cursorBlink="false"` on
a device where the screen should go idle.

#### Focus

A text input receives the keys of `Manager::ProcessTextInput()` only while it
is the active input. Clicking the field makes it active, and `SetActiveInput`
does the same from JavaScript or from C++.

A device with no touchscreen has nothing to click, so `autoFocus="true"` marks
the field that becomes active when a screen holding it is opened. The element
is found by its id at that moment, thus a field inside a prefab gives the focus
to the instance on the screen and not to the prefab. Only one element can hold
the request; a second `autoFocus` replaces the first and logs a warning. When
the opening screen does not hold the element, the current focus stays as it is.

Note that `autoFocus` triggers the keyboard popup, exactly as a click does,
when the keyboard has `autoPopup` set.

#### Example

```xml
<TextInput id="name" basicText="Name" font="mona26"
    x="0" y="0" width="426" height="34"
    borderType="box" borderArcRadius="12"
    backgroundColor="#FF191A1C" textColor="#FF9EA2A6"
    cursor="true" cursorColor="#FFECEDEE" autoFocus="true" />
```

## List of screens

### GridView

Arranges its chilren elements in a grid layout.

#### Attributes

* overscrollEnabled
* overscrollHeight
* scrollingEnabled
* overscrollColor
* elementWidth
* elementHeight
* verticalOffset

#### Example

```xml
<GridView id="grid" x="0" y="0" width="140" height="140" backgroundColor="#FF0A0A0A" elementWidth="40" elementHeight="40" horizontalOffset="5" verticalOffset="5" selection="true" >

    <GridRow id="monthdays1" >
        <button id="0" text="0" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
        <button id="1" text="1" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
        <button id="2" text="2" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
    </GridRow>

    <GridRow id="monthdays2" >
        <button id="3" text="3" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
        <button id="4" text="4" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
        <button id="5" text="5" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
    </GridRow>

    <GridRow id="monthdays3" >
        <button id="6" text="6" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
        <button id="7" text="7" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
        <button id="8" text="8" font="mona14" backgroundColor="#FF0A0A0A" activeBackgroundColor="#FF0059EC" textColor="#FFECEDEE" onClick="SomeCallback" />
    </GridRow>

</GridView>
```

### ListView

Arranges its chilren elements into a list.

#### Attributes

* overscrollEnabled
* overscrollHeight
* splitLineColor
* overscrollColor
* scrollIndicatorColor

#### Example

```xml
<ListView id="list" x="0" y="0" width="200" height="200">

    <ListItem backgroundColor="#ffff0000" id="item1" height="50" type="StdListField" text="first" textColor="#ffffffff" font="mona12" />
    <ListItem backgroundColor="#ff00ff00" id="item2" height="50" type="StdListField" text="second" textColor="#ffffffff" font="mona12" />
    <ListItem backgroundColor="#ff0000ff" id="item3" height="50" type="StdListField" text="third" textColor="#ffffffff" font="mona12" />

</ListView>
```

### ScrollPanel

Allows to arrange its children elements inside the container in a custom way, defined by each component's `x` and `y`.

#### Attributes

* overscrollEnabled
* overscrollHeight
* splitLineColor
* overscrollColor
* scrollIndicatorColor

#### Example

```xml
<ScrollPanel id="scroll" x="0" y="0" width="100" height="100" overscrollBarColor="#FF0E0F10" >

    <Button id="add" text="Add" font="mona12" x="5" y="5" width="40" height="40" textColor="#FFFF575E" onClick="SomeCallback" />
    <Button id="new" text="New" font="mona12" x="55" y="5" width="40" height="40" textColor="#FFFF575E" onClick="SomeCallback" />
    <Button id="cancel" text="Cancel" font="mona12" x="5" y="50" width="90" height="40" textColor="#FFFF575E" onClick="SomeCallback" />

</ScrollPanel>
```

### Other screens

Screens with no special attributes

#### CustomView

```
<customView id="start" backgroundColor="#FF4287F5">
        <button id="test_button" image="button_image" x="10" y="10" width="100" height="100" textColor="#ff00ff00" activeTextColor="#ffff00ff" onClick="ButtonCallback" text="TEST" font="roboto-medium" />
    <clock id="test_clock" x="150" y="10" width="100" height="100" font="roboto-medium" foregroundColor="#fffff000" format="%H:%M:%S" />
    <slider id="vertical_slider" x="300" y="10" width="20" height="100" scrollColor="#ffff0000" activeBarColor="#ff00ff00" />
    <slider id="horizontal_slider" x="340" y="10" width="100" height="20" scrollColor="#fffcba03" activeBarColor="#ffa903fc" />
</customView>
```

#### Header

```
<header height="50" backgroundColor="#ff000000">
    <label id="h_label" text="Header (Label)" font="roboto-medium" alignment="Center" x="0" y="0" width="800" height="50" />
</header>
```

#### Popup

```
<popup id="test_popup" backgroundColor="#ff000000" x="250" y="200" width="300" height="200">
        <button id="close_popup_btn" x="100" y="10" width="100" height="50" backgroundColor="#ffffffff" textColor="#ff0000ff" activeTextColor="#ffff00ff" onClick="ClosePopup" text="Close" font="roboto-medium" />
        <label id="popup_label" font="roboto-medium" x="0" y="100" width="300" height="50" text="This is a Popup." />
</popup>
```

## List of special components

### guiConfig

#### Attributes

* touchRegionModificator
* dotColor
* dotActiveColor
* dotDistance
* dotRadius
* dotYPos
* debugDot

#### Example

```xml
<guiConfig dotColor="#ffffffff"></guiConfig>
```

### palette

A set of named colors. With more than one palette the whole GUI can change its colors at once, e.g. between a light and a dark theme.

#### Attributes

* id

It contains `<color>` elements with the attributes:

* name
* value (`#aarrggbb`)

#### Example

```xml
<palette id="light">
    <color name="surface" value="#FFFFFFFF"/>
    <color name="text" value="#FF1F1F1F"/>
    <color name="accent" value="#FF0B57D0"/>
</palette>
<palette id="dark">
    <color name="surface" value="#FF1B1C1F"/>
    <color name="text" value="#FFE8EAED"/>
</palette>

<customView id="home" backgroundColor="@surface">
    <label id="title" x="0" y="0" width="200" height="40" text="Settings" textColor="@text"/>
</customView>
```

The first palette is the one used at the start, `SetPalette("dark")` in JavaScript changes it.
A color that a palette does not have is taken from the first one, here `accent`.

Every color attribute of every component takes `@name`. An attribute that uses another one by default, e.g. `activeBackgroundColor` uses `backgroundColor`, also follows the palette with it.
The colors of `guiConfig` are set only once, with the first palette.

### stylesheet (UNIMPLEMENTED)

The current version of grvl only implements parsing, the stylesheet is not applied.

#### Example

```xml
<stylesheet>
    label {
        bgColor: "red"
    }
</stylesheet>
```

### keypadMapping

SDL (LinuxDesktop), LinuxNative and the [web backend](web.md) install default keyboard mappings during
application setup, before XML is loaded. Standard keys therefore need only an
action declaration inside a view, for example:

```xml
<key id="backspace" onPress="Backspace"/>
<key id="escape" onPress="QuitApplication"/>
```

`Backspace` and `QuitApplication` here are application-provided callbacks, not
built-in actions.
Default IDs are identical across these backends:

* `a`–`z`, `0`–`9`, `space`, `tab`, `enter`, `backspace`, `escape`
* `minus`, `equals`, `leftbracket`, `rightbracket`, `backslash`, `semicolon`,
  `apostrophe`, `grave`, `comma`, `period`, `slash`
* `leftshift`, `rightshift`, `leftctrl`, `rightctrl`, `leftalt`, `rightalt`,
  `leftmeta`, `rightmeta`, `menu`, `capslock`
* `f1`–`f24`, `printscreen`, `scrolllock`, `pause`
* `insert`, `delete`, `home`, `end`, `pageup`, `pagedown`, `left`, `right`, `up`, `down`
* `numlock`, `kp_0`–`kp_9`, `kp_period`, `kp_divide`, `kp_multiply`, `kp_minus`,
  `kp_plus`, `kp_enter`, `kp_equals`, `kp_comma`
* `mute`, `volumeup`, `volumedown`, `playpause`, `stop`, `nexttrack`, `previoustrack`

Letter and punctuation IDs follow SDL key symbols on desktop and physical evdev
keys (US key names) on LinuxNative. The web backend uses the SDL key symbols. Other platforms and applications that
initialize `Manager` directly must provide their own mappings.

#### Numeric keypad behavior (LinuxDesktop and LinuxNative)

In navigation mode (normally with Num Lock disabled), the numeric keypad uses
these existing navigation IDs rather than separate `kp_left`, `kp_home`, etc. IDs:

| Keypad key | Navigation ID |
| --- | --- |
| `kp_7` | `home` |
| `kp_8` | `up` |
| `kp_9` | `pageup` |
| `kp_4` | `left` |
| `kp_6` | `right` |
| `kp_1` | `end` |
| `kp_2` | `down` |
| `kp_3` | `pagedown` |
| `kp_0` | `insert` |
| `kp_period` | `delete` |

With Num Lock enabled, these keys retain their normal `kp_*` mappings. Shift can
temporarily reverse Num Lock behavior. LinuxNative uses XKB's interpretation,
while LinuxDesktop handles Num Lock and Shift through SDL modifiers. `kp_5`
does not have a navigation equivalent and retains its own mapping.

The translation happens in the platform backend before key events reach
`Manager`. For example, with navigation mode active, keypad 4 triggers a
`<key id="left">` handler, even when `<key id="kp_4">` is also declared. In
numeric mode it triggers `kp_4` instead. Applications declaring standard
navigation keys in their view therefore need no additional keypad bindings.

Keypad Enter differs: it always has the `kp_enter` mapping, independently of
Num Lock. If the active view defines `<key id="kp_enter">`, that handler takes
precedence. Otherwise the key falls back to `<key id="enter">`, including
matching press and release events.

`keypadMapping` is optional. Its entries override defaults **by numeric code**;
unmentioned defaults remain. Giving another code the same ID adds an alias rather
than removing the original binding. Codes retain their backend-specific meaning:
SDL2 key symbols on desktop, evdev codes on LinuxNative. For example, Backspace
is `8` on SDL and `14` on LinuxNative. Codes support unsigned 32-bit values, including
full SDL special-key symbols (e.g. Left is `1073741904`). Explicit legacy bindings
using truncated 16-bit SDL codes are still honored ahead of backend defaults;
an explicit full-width binding takes precedence over a legacy binding. New XML
should use full-width values to avoid the ambiguity of truncated codes.

LinuxNative retains its existing modifier encoding: OR the evdev code with
`1024` for Ctrl, `2048` for Alt, and `4096` for Shift. Exact modified mappings take
precedence, falling back to the unmodified code. SDL continues to send key symbols
without this modifier encoding.

Contains key elements with the following attributes:

* id
* code (int)
* repeat (int, optional; repeat interval in milliseconds, default `30`)

#### Example

```xml
<keypadMapping>
    <key id="space" code="456" repeat="200"/>
    <key id="enter" code="789" repeat="100"/>
</keypadMapping>
```
