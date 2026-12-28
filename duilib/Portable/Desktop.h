#pragma once
#include "Scene.h"
#include "Renderer.h"
#include "runtime/Dispatcher.h"

class NimDesktop final
{
  public:
    static std::unique_ptr<NimDispatcher> NewDispatcher();
    static void Run(NimDispatcher& dispatcher, NimScene& scene, const std::wstring& title);
};
