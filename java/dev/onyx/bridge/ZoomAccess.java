package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.Options;











public final class ZoomAccess {
    private ZoomAccess() {}






    public static float fov(float stock) {
        try {
            Minecraft client = Minecraft.getInstance();
            Options options = client == null ? null : client.options;



            float[] values = {stock, options != null && options.smoothCamera ? 1 : 0, 0};
            if (!NativeBridge.onZoom(values)) return stock;
            if (options != null && values[2] != 0) options.smoothCamera = values[1] != 0;
            return Float.isFinite(values[0]) && values[0] > 0 ? values[0] : stock;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Zoom unavailable: ", error);
            return stock;
        }
    }






    public static boolean hideHand() {


        return NativeBridge.onZoomHand() || CameraAccess.hideHand();
    }
}
