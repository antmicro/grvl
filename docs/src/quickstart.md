# Quickstart

## Linking (CMAKE)

### Standalone

Pull grvl and link it in your project:

```cmake
add_subdirectory(GRVL_SOURCE_DIR)
target_link_libraries(app PRIVATE grvl)
```

### Zephyr

```cmake
set(GRVL_ZEPHYR ON)
add_subdirectory(GRVL_SOURCE_DIR)
target_link_libraries(app PRIVATE grvl)
```

### Web

The web backend needs no application, see [Web](web.md).

## Minimal example

```cpp
#include <grvl/grvl.h>
#include <grvl/Manager.h>
#include <grvl/render/SoftwareCompositor.h>
...
int main(){
    ...
    // initialize callbacks
    gui_callbacks_t callbacks;
    callbacks.dma_operation = dma_operation;
    callbacks.dma_operation_clt = dma_operation_clt;
    callbacks.dma_fill = dma_fill;
    callbacks.wait_for_vsync = wait_for_vsync;
    callbacks.flipping_completed = flipping_completed;
    callbacks.set_layer_pointer = set_layer_poiner;
    callbacks.gui_printf = gui_printf;
    callbacks.get_timestamp = get_timestamp;
    grvl::Init(&callbacks);

    // initialize the manager with a compositor drawing in the display's pixel format,
    // in framebuffers of its own or in two given ones: { FRAMEBUFFER_1, FRAMEBUFFER_2 }
    auto compositor = std::make_unique<SoftwareCompositor>(WIDTH, HEIGHT, Format::XRGB8888);
    compositor->SetRotation(IS_ROTATED);
    Manager::Initialize(WIDTH, HEIGHT, std::move(compositor));

    // fill the gui media
    Manager::GetInstance()
        .AddFontToFontContainer(FONT_NAME_USED_IN_XML, new GrvlBakedFont(FONT_PATH))
        .AddImageContentToContainer(IMAGE_NAME_USED_IN_XML, new ImageContent(IMAGE_PATH))
        .AddCallbackToContainer(CALLBACK_NAME_USED_IN_XML, (grvl::Event::CallbackPointer) callback_function)
        .BuildFromXML(XML_PATH)
        .InitializationFinished();

    while(running){
        // update gui
        Manager::GetInstance().MainLoopIteration();
        ...
        platform_specific_wait(); // e.g. SDL_WaitEventTimeout or k_msleep
        ...

        // update specific components
        ProgressBar* progressBar = dynamic_cast<ProgressBar*>(displayManager->GetActiveScreen()->GetElement("progress_bar"));
        progressBar->SetProgressValue(counter % 100);
        ...
        // handle events
        Manager::GetInstance().ProcessTouchPoint(state, x, y);
    }
}
```

The pixel format and the compositor are chosen by the application.
The platform applications (`LinuxDesktopApp`, `LinuxNativeApp`, `ZephyrApp`) initialize the manager for you.

For more in-detail examples see [the Examples chapter](examples.md).
