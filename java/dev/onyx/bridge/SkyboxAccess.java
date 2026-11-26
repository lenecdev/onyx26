package dev.onyx.bridge;

import com.mojang.blaze3d.pipeline.RenderTarget;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.GameRenderer;
import net.minecraft.client.renderer.state.level.CameraRenderState;
import org.joml.Matrix4f;









public final class SkyboxAccess {
    private SkyboxAccess() {}








    public static boolean drawSky() {

        if (!NativeBridge.onSkyHidden()) return false;
        try {
            Minecraft client = Minecraft.getInstance();
            if (client == null) return false;
            GameRenderer renderer = client.gameRenderer;
            if (renderer == null) return false;
            RenderTarget target = renderer.mainRenderTarget();





            CameraRenderState camera = renderer.gameRenderState().levelRenderState.cameraRenderState;
            if (target == null || camera == null) return false;
            Matrix4f projection = camera.projectionMatrix;
            Matrix4f rotation = camera.viewRotationMatrix;
            if (projection == null || rotation == null) return false;





            float[] inverse = new float[16];
            new Matrix4f(projection).mul(rotation).invert().get(inverse);
            return NativeBridge.onSkybox(target, inverse);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Skybox unavailable: ", error);
            return false;
        }
    }


    public static boolean hideSky() {
        return NativeBridge.onSkyHidden();
    }


    public static boolean hideClouds() {
        return NativeBridge.onCloudsHidden();
    }
}
