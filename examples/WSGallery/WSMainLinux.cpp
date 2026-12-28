#include "NimEmbeddedResources.h"
#include "duilib/Portable/Desktop.h"
#include "WSGalleryData.h"
#include <clocale>
#include <iostream>

int main()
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
        scene.root = document.Load("gallery.xml");
        WSGalleryData samples;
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
        scene.nativeFrame = true;
        auto loop = NimDesktop::NewDispatcher();
        NimDesktop::Run(*loop, scene, L"NIM UI · WSGallery");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
