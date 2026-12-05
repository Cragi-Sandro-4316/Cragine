#pragma once

#include "Module/Module.h"
#include "Core/App.h"
#include "RenderModule/RenderContext.h"
#include "RenderModule/RenderSystems.h"
#include <vulkan/vulkan.h>

namespace crg {

    class RenderModule : public Module {
        virtual void build(App& app) {
            app.addResource<renderer::RenderContext>(app.getWindow());

            app.addSystem(Update, renderer::render);
        }
    };

}
