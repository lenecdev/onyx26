package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.gui.screens.TitleScreen;














public final class BackgroundAccess {
    private BackgroundAccess() {}






    public static final int BACKGROUND = 0xFF0B0B0D;














    public static volatile boolean painting;






    public static boolean hide(Screen screen) {
        if (!NativeBridge.enabled || screen == null) return false;
        try {


            if (screen.getClass().getName().startsWith("dev.onyx.")) return false;



            if (screen instanceof TitleScreen) return false;
            Minecraft client = Minecraft.getInstance();
            return client != null && client.level == null;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Menu background unavailable: ", error);
            return false;
        }
    }









    public static boolean draw(Screen screen, GuiGraphicsExtractor graphics) {
        if (graphics == null || !hide(screen)) return false;
        if (painting) return true;
        try {
            graphics.fill(0, 0, graphics.guiWidth(), graphics.guiHeight(), BACKGROUND);
            return true;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Menu background unavailable: ", error);
            return false;
        }
    }
}
