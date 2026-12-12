#pragma once
#include "Application.h"
#include "Utils/PlatformPaths.h"

extern Axiom::Application* Axiom::createApplication(int argc, char** argv, const std::filesystem::path& axiomRootDir);

int main(int argc, char** argv) {
#ifdef AX_SHIPPING
    const std::filesystem::path engineRoot = Axiom::PlatformPaths::resourceDirectory() / "Axiom";
#else
    const std::filesystem::path engineRoot = std::filesystem::path(AX_ROOT_DIR);
#endif
    auto app = Axiom::createApplication(argc, argv, engineRoot);
    app->run();
    delete app;
#ifdef AX_DEBUG
    std::cin.get();
#endif
}
