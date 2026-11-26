#pragma once
#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "additive_sprite_spv.hpp"
#include "norender_fire_spv.hpp"
#include "hurt_glow_spv.hpp"
#include <cstddef>
#include <cstdio>
#include <stdexcept>

namespace onyx {











class AdditivePass {
    VkDevice device{};
    VkFormat format{};
    VkPipeline pipeline{};
    VkPipelineLayout built_for{};
    VkShaderModule vertex{}, fragment{};
    bool failed{}, fire{},hurt{};
#define DISPATCH(name) PFN_##name name{}
    DISPATCH(vkCreateShaderModule); DISPATCH(vkDestroyShaderModule);
    DISPATCH(vkCreateGraphicsPipelines); DISPATCH(vkDestroyPipeline);
    DISPATCH(vkCmdBindPipeline);
#undef DISPATCH
    static void check(VkResult result) {
        if (result != VK_SUCCESS) throw std::runtime_error("Additive pipeline creation failed");
    }
    void build(VkPipelineLayout layout) {
        VkShaderModuleCreateInfo shader{};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.codeSize = hurt ? sizeof(hurt_glow_vert) : fire ? sizeof(norender_fire_vert) : sizeof(additive_sprite_vert);
        shader.pCode = hurt ? hurt_glow_vert : fire ? norender_fire_vert : additive_sprite_vert;
        check(vkCreateShaderModule(device, &shader, nullptr, &vertex));
        shader.codeSize = hurt ? sizeof(hurt_glow_frag) : fire ? sizeof(norender_fire_frag) : sizeof(additive_sprite_frag);
        shader.pCode = hurt ? hurt_glow_frag : fire ? norender_fire_frag : additive_sprite_frag;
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
        VkVertexInputBindingDescription binding{0, sizeof(ImDrawVert), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attributes[3]{
            {0, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(ImDrawVert, pos))},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(ImDrawVert, uv))},
            {2, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<uint32_t>(offsetof(ImDrawVert, col))}};
        VkPipelineVertexInputStateCreateInfo input{};
        input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = 3;
        input.pVertexAttributeDescriptions = attributes;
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
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{};
        samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;


        VkPipelineColorBlendAttachmentState attachment{};
        attachment.blendEnable = VK_TRUE;
        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        attachment.dstColorBlendFactor = (fire || hurt) ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
        attachment.colorBlendOp = attachment.alphaBlendOp = VK_BLEND_OP_ADD;
        attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo blend{};
        blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.attachmentCount = 1;
        blend.pAttachments = &attachment;
        VkPipelineDepthStencilStateCreateInfo depth{};
        depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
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
        info.pDepthStencilState = &depth;
        info.pColorBlendState = &blend;
        info.pDynamicState = &dynamic;
        info.layout = layout;
        check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline));
        built_for = layout;
    }
    void bind() {
        auto* state = static_cast<ImGui_ImplVulkan_RenderState*>(ImGui::GetPlatformIO().Renderer_RenderState);
        if (!state || !state->CommandBuffer || !state->PipelineLayout || !device) return;



        if (pipeline && built_for != state->PipelineLayout) return;
        if (!pipeline && !failed) {
            try {
                build(state->PipelineLayout);
            } catch (const std::exception& error) {
                failed = true;
                release();
                std::fprintf(stderr, "[onyx] Additive blending unavailable: %s\n", error.what());
            }
        }
        if (pipeline) vkCmdBindPipeline(state->CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    }
    void release() {
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        if (vertex) vkDestroyShaderModule(device, vertex, nullptr);
        if (fragment) vkDestroyShaderModule(device, fragment, nullptr);
        pipeline = VK_NULL_HANDLE;
        vertex = fragment = VK_NULL_HANDLE;
        built_for = VK_NULL_HANDLE;
    }
public:

    void init(const OnyxVulkanConfig& c, VkFormat color_format, bool fire_shader=false,bool hurt_shader=false) {
        shutdown();
        device = c.device;
        format = color_format;
        fire = fire_shader;hurt=hurt_shader;
#define LOAD(name) name = reinterpret_cast<PFN_##name>(c.get_device_proc_addr(device, #name)); \
        if (!name) { device = VK_NULL_HANDLE; return; }
        LOAD(vkCreateShaderModule); LOAD(vkDestroyShaderModule);
        LOAD(vkCreateGraphicsPipelines); LOAD(vkDestroyPipeline);
        LOAD(vkCmdBindPipeline);
#undef LOAD
    }
    void shutdown() {
        if (device) release();
        failed = false;
        device = VK_NULL_HANDLE;
    }



    bool available() const {return pipeline != VK_NULL_HANDLE;}
    bool settled() const { return pipeline || failed || !device; }


    static void begin(const ImDrawList*, const ImDrawCmd* command) {
        static_cast<AdditivePass*>(command->UserCallbackData)->bind();
    }
};
}
