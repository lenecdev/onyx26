package dev.onyx.bridge;

import com.mojang.blaze3d.pipeline.RenderTarget;
import net.minecraft.client.renderer.fog.FogData;
import org.joml.Matrix4f;









public final class FogAccess {
    private FogAccess() {}






    public static void apply(FogData data) {
        if (data == null || data.color == null) return;
        try {
            float[] values = {
                data.environmentalStart, data.environmentalEnd,
                data.renderDistanceStart, data.renderDistanceEnd,
                data.skyEnd, data.cloudEnd,
                data.color.x, data.color.y, data.color.z, data.color.w
            };
            if (!NativeBridge.onFog(values)) return;
            data.environmentalStart = values[0];
            data.environmentalEnd = values[1];
            data.renderDistanceStart = values[2];
            data.renderDistanceEnd = values[3];
            data.skyEnd = values[4];
            data.cloudEnd = values[5];
            data.color.set(values[6], values[7], values[8], values[9]);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Fog values unavailable: ", error);
        }
    }







    public static void worldRendered(RenderTarget target, Matrix4f projection) {
        if (target == null || projection == null) return;
        try {





            NativeBridge.onWorldRendered(target, projection.m22(), projection.m32(), WeatherAccess.frame());
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Fog render target unavailable: ", error);
        }
    }
}
