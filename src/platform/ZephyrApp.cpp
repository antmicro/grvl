
#include <grvl/Manager.h>
#include <grvl/platform/Dma2d.h>
#include <grvl/platform/ZephyrApp.h>
#include <grvl/render/SoftwareCompositor.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zephyr/logging/log.h>

// TODO: rename to 'grvl' - can't do it now as it conflicts with the demo
LOG_MODULE_REGISTER(lib_grvl, LOG_LEVEL_INF);

static void ZephyrInputCallback(input_event* evt, void* user_data)
{
    if(auto* app = static_cast<grvl::ZephyrApp*>(grvl::Application::GetInstance())) {
        app->HandleInput(evt);
    }
}

INPUT_CALLBACK_DEFINE(nullptr, ZephyrInputCallback, nullptr);

static uint64_t GetTimestamp()
{
    return static_cast<uint64_t>(k_uptime_get());
}

namespace grvl {

    void ZephyrApp::HandleInput(input_event* evt)
    {
        switch(evt->code) {
            case INPUT_BTN_TOUCH:
                touch.pressed = evt->value;
                break;

            case INPUT_ABS_X:
                touch.x = evt->value;
                break;

            case INPUT_ABS_Y:
                touch.y = evt->value;
                break;

            default:
                LOG_WRN_ONCE("Unknown input event %d", evt->code);
                break;
        }

        if(evt->sync && k_msgq_put(&touch_queue, &touch, K_NO_WAIT) != 0) {
            // Only when nothing is polled for long. The latest state counts more than the oldest one.
            TouchState oldest;
            k_msgq_get(&touch_queue, &oldest, K_NO_WAIT);
            k_msgq_put(&touch_queue, &touch, K_NO_WAIT);
        }
    }

    // The grvl format to draw a display's frames in
    static Format FormatOfDisplay(display_pixel_format pixel_format, int bpp)
    {
        switch(pixel_format) {
            case PIXEL_FORMAT_RGB_888:
                return Format::RGB888;
            case PIXEL_FORMAT_RGB_565:
                return Format::RGB565;
            case PIXEL_FORMAT_L_8:
                return Format::L8;
            case PIXEL_FORMAT_XRGB_8888:
            // grvl draws opaque frames, the display's alpha channel is left unused
            case PIXEL_FORMAT_ARGB_8888:
                return Format::XRGB8888;
            default:
                break;
        }

        // Formats grvl can't draw in exactly: keep drawing in a format of the same size
        LOG_WRN("Display pixel format 0x%x has no matching grvl format, guessing by its size", pixel_format);
        switch(bpp) {
            case 1:
                return Format::L8;
            case 2:
                return Format::RGB565;
            case 3:
                return Format::RGB888;
            default:
                return Format::XRGB8888;
        }
    }

    bool ZephyrApp::InitDisplay(const device* dev)
    {
        struct display_capabilities caps;

        if(!device_is_ready(dev)) {
            LOG_ERR("Display %s initialization failed", dev->name);
            return false;
        }

        display_get_capabilities(dev, &caps);

        this->width = caps.x_resolution;
        this->height = caps.y_resolution;
        this->bpp = DISPLAY_BITS_PER_PIXEL(caps.current_pixel_format) / 8;

        if(width == 0 || height == 0 || bpp == 0) {
            return false;
        }

        this->format = FormatOfDisplay(caps.current_pixel_format, bpp);

        display_descriptor = {};
        display_descriptor.buf_size = width * height * bpp;
        display_descriptor.pitch = width;
        display_descriptor.width = width;
        display_descriptor.height = height;

        LOG_INF("Using display %s, (width: %d, height: %d, bpp: %d, size: %d)", dev->name, width, height, bpp, display_descriptor.buf_size);

        display_blanking_off(dev);
        return true;
    }

    ZephyrApp::ZephyrApp(const device* display, bool sideways)
        : Application(0, 0, sideways)
    {
        display_device = display;
        k_msgq_init(&touch_queue, reinterpret_cast<char*>(touch_queue_buffer), sizeof(TouchState), ARRAY_SIZE(touch_queue_buffer));
    }

    ZephyrApp::~ZephyrApp()
    {
    }

    void ZephyrApp::SetCallbacks(gui_callbacks_t& callbacks)
    {
        Dma2dSetCallbacks(callbacks);

        callbacks.set_layer_pointer = Application::SetFramebuffer;
        callbacks.get_timestamp = GetTimestamp;

        callbacks.logger = [](LogLevel level, const char* text) {
            if(level == TRACE) {
                LOG_DBG("%s", text);
                return;
            }
            if(level == INFO) {
                LOG_INF("%s", text);
                return;
            }
            if(level == WARN) {
                LOG_WRN("%s", text);
                return;
            }
            if(level == ERROR) {
                LOG_ERR("%s", text);
                return;
            }

            LOG_WRN_ONCE("Got unknown log level from grvl!?");
            LOG_ERR("(invalid) %s", text);
        };
    }

    bool ZephyrApp::Setup()
    {
        if(InitDisplay(display_device) == false) {
            return false;
        }

        Dma2dInit();
        auto compositor = std::make_unique<SoftwareCompositor>(width, height, format);
        compositor->SetRotation(sideways);
        Manager::Initialize(width, height, std::move(compositor));
        Manager::GetInstance().SetIdleThrottle(true);
        return true;
    }

    void ZephyrApp::Render()
    {
        Manager& manager = Manager::GetInstance();
        this->frame_drawn = manager.ShouldRedraw();

        manager.MainLoopIteration(frame_drawn);
    }

    void ZephyrApp::Swap()
    {
        Stopwatch watch {};

        if(frame_drawn) {
            display_write(display_device, 0, 0, &display_descriptor, framebuffer);
        }

        Manager::GetInstance().perf.swap_times.put(watch.stop());
    }

    void ZephyrApp::Poll()
    {
        Manager& manager = Manager::GetInstance();

        TouchState state;
        bool changed = false;
        while(k_msgq_get(&touch_queue, &state, K_NO_WAIT) == 0) {
            changed = true;
            processed_touch = state;
            manager.ProcessTouchPoint(state.pressed, state.x, state.y);
        }

        if(!changed) {
            // also without a change, for long presses
            manager.ProcessTouchPoint(processed_touch.pressed, processed_touch.x, processed_touch.y);
        }
    }

}
