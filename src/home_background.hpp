#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "home_background_spv.hpp"
#include "home_timing.hpp"
#include "ui/layout.hpp"
#include <stdexcept>

namespace onyx {



class HomeBackground {
    VkDevice device{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkShaderModule vertex{}, fragment{};
    struct Push {
        float width, height, phase, wipe, flip, scale, feather, tilt;
    };
    static_assert(sizeof(Push) == 8 * sizeof(float));
    VkCommandBuffer commands{};
    Push push{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreatePipelineLayout); DISPATCH(vkDestroyPipelineLayout);
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCmdBindPipeline); DISPATCH(vkCmdSetViewport); DISPATCH(vkCmdSetScissor);
    DISPATCH(vkCmdPushConstants); DISPATCH(vkCmdDraw);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Home background pipeline creation failed");
    }
    void record() const {
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        const VkViewport viewport{0, 0, push.width, push.height, 0, 1};
        const VkRect2D scissor{{0, 0}, {static_cast<uint32_t>(push.width), static_cast<uint32_t>(push.height)}};
        vkCmdSetViewport(commands, 0, 1, &viewport);
        vkCmdSetScissor(commands, 0, 1, &scissor);
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
        vkCmdDraw(commands, 3, 1, 0, 0);
    }
public:
    bool ready() const { return pipeline != VK_NULL_HANDLE; }
    void init(const OnyxVulkanConfig& c, VkFormat format) {
        device = c.device;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(device, #name)); \
        if (!name) throw std::runtime_error("Missing home background dispatch: " #name)
        LOAD(vkCreatePipelineLayout); LOAD(vkDestroyPipelineLayout);
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCmdBindPipeline); LOAD(vkCmdSetViewport); LOAD(vkCmdSetScissor);
        LOAD(vkCmdPushConstants); LOAD(vkCmdDraw);
#undef LOAD
        try {
            VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
            VkPipelineLayoutCreateInfo pipeline_layout{};
            pipeline_layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            pipeline_layout.pushConstantRangeCount = 1;
            pipeline_layout.pPushConstantRanges = &constants;
            check(vkCreatePipelineLayout(device, &pipeline_layout, nullptr, &layout));
            VkShaderModuleCreateInfo shader{};
            shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            shader.codeSize = sizeof(home_background_vert);
            shader.pCode = home_background_vert;
            check(vkCreateShaderModule(device, &shader, nullptr, &vertex));
            shader.codeSize = sizeof(home_background_frag);
            shader.pCode = home_background_frag;
            check(vkCreateShaderModule(device, &shader, nullptr, &fragment));
            VkPipelineShaderStageCreateInfo stages[2]{};
            for (auto& stage : stages) {
                stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
                stage.pName = "main";
            }
            stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
            stages[0].module = vertex;
            stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = fragment;
            VkPipelineVertexInputStateCreateInfo input{};
            input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            VkPipelineInputAssemblyStateCreateInfo assembly{};
            assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            VkPipelineViewportStateCreateInfo viewport{};
            viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            viewport.viewportCount = viewport.scissorCount = 1;
            VkPipelineRasterizationStateCreateInfo raster{};
            raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            raster.polygonMode = VK_POLYGON_MODE_FILL;
            raster.cullMode = VK_CULL_MODE_NONE;
            raster.lineWidth = 1;
            VkPipelineMultisampleStateCreateInfo samples{};
            samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
            VkPipelineColorBlendAttachmentState attachment{};
            attachment.blendEnable = VK_TRUE;
            attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            attachment.colorBlendOp = attachment.alphaBlendOp = VK_BLEND_OP_ADD;
            attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            VkPipelineColorBlendStateCreateInfo blend{};
            blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            blend.attachmentCount = 1;
            blend.pAttachments = &attachment;
            VkDynamicState dynamic_states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
            VkPipelineDynamicStateCreateInfo dynamic{};
            dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dynamic.dynamicStateCount = 2;
            dynamic.pDynamicStates = dynamic_states;
            VkPipelineRenderingCreateInfo rendering{};
            rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
            rendering.colorAttachmentCount = 1;
            rendering.pColorAttachmentFormats = &format;
            VkGraphicsPipelineCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            info.pNext = &rendering;
            info.stageCount = 2;
            info.pStages = stages;
            info.pVertexInputState = &input;
            info.pInputAssemblyState = &assembly;
            info.pViewportState = &viewport;
            info.pRasterizationState = &raster;
            info.pMultisampleState = &samples;
            info.pColorBlendState = &blend;
            info.pDynamicState = &dynamic;
            info.layout = layout;
            check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline));
        } catch (...) {
            shutdown();
            throw;
        }
    }
    void shutdown() {
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        if (vertex) vkDestroyShaderModule(device, vertex, nullptr);
        if (fragment) vkDestroyShaderModule(device, fragment, nullptr);
        if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
        pipeline = VK_NULL_HANDLE;
        vertex = fragment = VK_NULL_HANDLE;
        layout = VK_NULL_HANDLE;
        commands = VK_NULL_HANDLE;
    }



    void draw(ImDrawList* list, VkCommandBuffer buffer, uint32_t width, uint32_t height,
              float phase, float wipe, float scale, bool flip) {
        commands = buffer;
        push = {static_cast<float>(width), static_cast<float>(height), phase,
                wipe, flip ? 1.0f : 0.0f, scale, ui::layout::home_wipe_feather, ui::layout::home_tilt};


        list->AddCallback([](const ImDrawList*, const ImDrawCmd* command) {
            static_cast<HomeBackground*>(command->UserCallbackData)->record();
        }, this);
        list->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }
};
}
