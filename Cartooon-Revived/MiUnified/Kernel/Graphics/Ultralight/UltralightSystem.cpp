#include "UltralightSystem.h"
#include <Ultralight/Ultralight.h>
#include <Ultralight/platform/Config.h>
#include <Ultralight/platform/Platform.h>
#include <AppCore/AppCore.h>

#pragma comment(lib, "Ultralight.lib")


ultralight::RefPtr<ultralight::Renderer> UltralightSystem::renderer_;

void UltralightSystem::Initialize() {
    ultralight::Platform::instance().set_font_loader(ultralight::GetPlatformFontLoader());
    ultralight::Platform::instance().set_file_system(ultralight::GetPlatformFileSystem("."));
    ultralight::Platform::instance().set_logger(ultralight::GetDefaultLogger("logs/ultralight.log"));

    ultralight::Config config;
    ultralight::Platform::instance().set_config(config);

    renderer_ = ultralight::Renderer::Create();
}


void UltralightSystem::Shutdown() {
    renderer_ = nullptr; // RefPtr‚È‚Ì‚ÅŽ©“®‰ð•ú‚³‚ê‚é
}

ultralight::Renderer* UltralightSystem::Renderer() {
    return renderer_.get();
}