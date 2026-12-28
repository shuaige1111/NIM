#include "NimEmbeddedResources.h"
#include "duilib/Portable/Desktop.h"
#include "WSDesigner.h"
#include <clocale>
#include <iostream>

int main(int argc, char** argv)
{
    std::setlocale(LC_CTYPE, "");
    try
    {
        WSRenderer::Start();
        NimResources resources;
        resources.Load(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                       NimEmbeddedResources::sha256.data());
        NimDocument document(resources);
        NimScene scene(document);
        scene.root = document.Load("designer.xml");
        WSDesigner samples;
        samples.focus = [&scene](const std::wstring& name)
        {
            scene.Focus(scene.Find(name));
        };
        samples.Bind(
            [&scene](const std::wstring& name)
            {
                auto* node = scene.Find(name);
                return node ? node->widget : nullptr;
            });
        for (auto name : {L"closebtn", L"minbtn", L"maxbtn", L"restorebtn"})
        {
            scene.root->Find(name)->visible = false;
        }
        if (argc == 2)
        {
            samples.OpenFile(NimResources::Wide(argv[1]));
        }
        scene.nativeFrame = true;
        auto loop = NimDesktop::NewDispatcher();
        NimDesktop::Run(*loop, scene, L"NIM UI · WSDesigner");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
