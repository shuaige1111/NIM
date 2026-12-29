#include "NimEmbeddedResources.h"
#include "duilib/Portable/Desktop.h"
#include "WSExample.h"
#include <clocale>
#include <iostream>

int main()
{
    if (!NimVersion::Compatible())
    {
        std::cerr << "Incompatible NIM runtime.\n";
        return 1;
    }
    std::setlocale(LC_CTYPE, "");
    try
    {
        WSRenderer::Start();
        NimResources resources;
        resources.Load(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                       NimEmbeddedResources::sha256.data());
        NimDocument document(resources);
        NimScene scene(document);
        scene.root = document.Load("layout.xml");
        WSExample example;
        if (!example.Bind(
                [&scene](const std::wstring& name)
                {
                    auto* node = scene.Find(name);
                    return node ? node->widget : nullptr;
                }))
        {
            std::cerr << "Missing SDK example controls.\n";
            return 1;
        }
        if (auto* bar = scene.root->Find(L"titlebar"))
        {
            bar->visible = false;
        }
        scene.nativeFrame = true;
        auto loop = NimDesktop::NewDispatcher();
        NimDesktop::Run(*loop, scene, L"NIM SDK");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
