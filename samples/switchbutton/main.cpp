#include <cstdlib>
#include <memory>

#include <grvl/Font.h>
#include <grvl/ImageContent.h>
#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/platform/LinuxGenericApp.h>

namespace {
    constexpr int WIDTH = 800;
    constexpr int HEIGHT = 480;
}

int main()
{
    grvl::Application* app = grvl::CreateGenericLinuxApp(WIDTH, HEIGHT);
    grvl::Application::Init(app);

    grvl::JSEngine::SetSourceCodeWorkingDirectory(ROMFS_PATH);
    grvl::Manager& manager = grvl::Manager::GetInstance();

    auto ttf = std::make_shared<grvl::TrueTypeData>(SAMPLE_FONT_PATH);
    manager.AddFontToFontContainer("normal", new grvl::TrueTypeFont(ttf, 20));
    manager.AddImageContentToContainer("signal", new grvl::ImageContent(ROMFS_PATH "/images/signal.png"));
    manager.AddImageContentToContainer("wifi", new grvl::ImageContent(ROMFS_PATH "/images/wifi.png"));

    grvl::JSEngine::AddGlobalFunction("Exit", [](duk_context*) -> duk_ret_t {
        std::exit(0);
        return grvl::JSEngine::NO_RETURN_VALUE; }, 0);

    manager.BuildFromXML(ROMFS_PATH "/gui.xml");
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    while(app->ShouldRun()) {
        app->Render();
        app->Swap();
        app->Poll();
    }

    delete app;
}
