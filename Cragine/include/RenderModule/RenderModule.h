#pragma once

#include "Module/Module.h"
#include "Core/App.h"
#include "RenderModule/RenderContext.h"
#include <vulkan/vulkan.h>

namespace crg {

    class RenderModule : public Module {
        virtual void build(App& app) {
            renderer::RenderContext(app.getWindow());
        }
    };

}
