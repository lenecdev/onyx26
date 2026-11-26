package dev.onyx.bridge;

import com.mojang.blaze3d.systems.RenderSystem;
import com.mojang.blaze3d.systems.ScissorState;
import com.mojang.blaze3d.vulkan.VulkanGpuTextureView;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.render.GuiItemAtlas;
import net.minecraft.client.renderer.item.TrackingItemStackRenderState;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.world.item.ItemDisplayContext;
import net.minecraft.world.item.ItemStack;


public final class InventoryIcons {
    private static GuiItemAtlas atlas;
    private InventoryIcons() {}
    public static long render(int[] ids,float[] rectangles) {
        var mc=Minecraft.getInstance();
        if(mc==null || !mc.isSameThread() || ids==null || ids.length==0 || ids.length>128
                || rectangles==null || rectangles.length<ids.length*4)return 0;
        var projection=RenderSystem.getProjectionMatrixBuffer();
        var projectionType=RenderSystem.getProjectionType();
        var color=RenderSystem.outputColorTextureOverride;
        var depth=RenderSystem.outputDepthTextureOverride;
        var scissor=new ScissorState(RenderSystem.getScissorStateForRenderTypeDraws());
        try {
            if(atlas==null)atlas=new GuiItemAtlas(mc.gameRenderer.featureRenderDispatcher(),1024,64);
            atlas.endFrame();
            var states=new TrackingItemStackRenderState[ids.length];
            var models=new java.util.HashSet<Object>();
            for(int i=0;i<ids.length;i++) {
                var item=BuiltInRegistries.ITEM.byId(ids[i]);
                if(item==null)continue;
                var state=new TrackingItemStackRenderState();
                mc.getItemModelResolver().updateForTopItem(state,new ItemStack(item),ItemDisplayContext.GUI,mc.level,mc.player,0);
                states[i]=state;models.add(state.getModelIdentity());
            }
            if(!atlas.tryPrepareFor(models))return 0;
            long view=0;
            for(int i=0;i<states.length;i++)if(states[i]!=null) {
                var slot=atlas.getOrUpdate(states[i]);
                if(slot==null || !(slot.textureView() instanceof VulkanGpuTextureView vk))continue;
                rectangles[i*4]=slot.u0();rectangles[i*4+1]=slot.v0();
                rectangles[i*4+2]=slot.u1();rectangles[i*4+3]=slot.v1();
                view=vk.vkImageView();
            }
            return view;
        } catch(Throwable error) {
            NativeBridge.warnOnce("[onyx] Inventory item atlas unavailable: ",error);
            return 0;
        } finally {
            RenderSystem.outputColorTextureOverride=color;RenderSystem.outputDepthTextureOverride=depth;
            RenderSystem.getScissorStateForRenderTypeDraws().setFrom(scissor);
            if(projection!=null)RenderSystem.setProjectionMatrix(projection,projectionType);
        }
    }

    public static void close() {if(atlas!=null){atlas.close();atlas=null;}}
}
