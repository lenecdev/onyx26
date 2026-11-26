package dev.onyx.bridge;

import java.util.ArrayList;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.gui.screens.TitleScreen;
import net.minecraft.client.gui.screens.multiplayer.JoinMultiplayerScreen;
import net.minecraft.client.gui.screens.multiplayer.SafetyScreen;
import net.minecraft.client.gui.screens.options.OptionsScreen;
import net.minecraft.client.gui.screens.worldselection.SelectWorldScreen;
import net.minecraft.client.input.CharacterEvent;
import net.minecraft.client.input.KeyEvent;
import net.minecraft.client.input.MouseButtonEvent;
import net.minecraft.network.chat.Component;







public final class MenuScreen extends Screen {

    public static final int HOME_NONE = 0, HOME_CANDIDATE = 1, HOME_INSTALLED = 2;
    private static MenuScreen active;
    private static MenuScreen home;
    private static MenuScreen owner;
    private static boolean closedByRequest;
    private static boolean homePending;



    private static java.lang.ref.WeakReference<net.minecraft.client.gui.components.Button> proxyButton =
        new java.lang.ref.WeakReference<>(null);
    private static Screen proxyReturn;
    private static boolean proxyRequested;
    private static java.lang.reflect.Method addWidget;
    private final Screen previous;
    private final boolean isHome;
    private final ArrayList<Integer> events = new ArrayList<>();
    private double wheelX, wheelY;

    private MenuScreen(Screen previous, boolean isHome) {
        super(Component.literal("Onyx"));
        this.previous = previous;
        this.isHome = isHome;
    }








    private static MenuScreen homeShowing(Screen current) {
        if (current instanceof MenuScreen screen) {
            if (screen.isHome) return screen;
            if (screen.previous instanceof MenuScreen parent && parent.isHome) return parent;
        }
        return null;
    }



    public static double[] frame(boolean menuRequested, boolean homeRequested) {
        Minecraft mc = Minecraft.getInstance();
        if (closedByRequest) {
            menuRequested = false;
            closedByRequest = false;
        }



        MenuScreen showing = homeShowing(mc.gui.screen());
        if (showing != null) home = showing;
        if (active != null && mc.gui.screen() != active) {
            active = null;
            menuRequested = false;
        }
        if (!menuRequested && active != null) {
            active.onClose();
            active = null;
        } else if (menuRequested && active == null && mc.level != null
                && mc.gui.overlay() == null && mc.gui.canInterruptScreen()) {


            active = new MenuScreen(mc.gui.screen(), false);
            mc.gui.setScreen(active);
        }



        if (homeRequested && showing == null && !homePending && mc.gui.screen() instanceof TitleScreen
                && mc.gui.overlay() == null && mc.gui.canInterruptScreen()) {
            homePending = true;
            mc.execute(() -> {
                homePending = false;
                Minecraft client = Minecraft.getInstance();
                if (client.gui.screen() instanceof TitleScreen) {


                    if (home == null) home = new MenuScreen(null, true);
                    client.gui.setScreen(home);
                }
            });
        }
        Screen current = mc.gui.screen();
        if (current instanceof JoinMultiplayerScreen multiplayer && home != null) offerProxy(mc, multiplayer);
        showing = homeShowing(current);
        if (showing != null) home = showing;
        int state = showing != null ? HOME_INSTALLED
            : current instanceof TitleScreen ? HOME_CANDIDATE : HOME_NONE;
        owner = active != null && current == active ? active
            : showing != null && current == showing ? showing : null;
        var window = mc.getWindow();
        boolean owns = active != null && current == active;
        boolean focused = owner != null && window.isFocused() && mc.gui.overlay() == null;
        double x = 0, y = 0, wx = 0, wy = 0;


        if (window.isFocused() && window.getScreenWidth() > 0 && window.getScreenHeight() > 0) {
            x = mc.mouseHandler.xpos() / window.getScreenWidth();
            y = mc.mouseHandler.ypos() / window.getScreenHeight();
        }
        if (focused) {
            wx = owner.wheelX;
            wy = owner.wheelY;
        }
        if (owner != null) {
            owner.wheelX = owner.wheelY = 0;
            if (!focused) owner.events.clear();
        }




        double density = window.getScreenWidth() > 0 && window.getWidth() > 0
            ? (double) window.getWidth() / window.getScreenWidth() : 1;
        return new double[]{owns ? 1 : 0, focused ? 1 : 0, window.getGuiScale(), x, y, wx, wy,
            state, density, mc.level != null && mc.player != null ? 1 : 0,
            current == null ? 0 : current instanceof net.minecraft.client.gui.screens.ChatScreen ? 1
                : owns ? 2 : 3,
            mc.gui.hud.isHidden() ? 1 : 0, mc.gui.overlay() != null ? 1 : 0,
            window.isFocused() ? 1 : 0,
            current instanceof net.minecraft.client.gui.screens.ChatScreen && window.handle() != 0
                ? org.lwjgl.glfw.GLFW.glfwGetMouseButton(window.handle(), 0) : 0,
            takeProxyRequest(showing != null && current == showing) ? 1 : 0,
            current instanceof net.minecraft.client.gui.screens.ChatScreen && window.handle() != 0
                ? org.lwjgl.glfw.GLFW.glfwGetMouseButton(window.handle(), 1) : 0};
    }





    public static Object[] infoSnapshot() {
        Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread()) return null;
        int ping = -1;
        var connection = mc.getConnection();
        if (connection != null && mc.player != null) {
            var info = connection.getPlayerInfo(mc.player.getUUID());
            if (info != null) ping = info.getLatency();
        }
        String name = mc.getUser() != null ? mc.getUser().getName() : "";
        var server = mc.getCurrentServer();
        String address = server != null && server.ip != null ? server.ip : "";
        var utf8 = java.nio.charset.StandardCharsets.UTF_8;
        return new Object[]{new int[]{mc.getFps(), ping}, name.getBytes(utf8), address.getBytes(utf8)};
    }




    private static String proxyLabel() {
        try {
            var loader = MenuScreen.class.getClassLoader();
            var proxy = Class.forName("dev.onyx.bridge.AccountProxy", true, loader);
            return (boolean) proxy.getMethod("enabled").invoke(null) ? "Proxy: On" : "Proxy: Off";
        } catch (ReflectiveOperationException | RuntimeException | LinkageError error) {
            return "Proxy";
        }
    }


    private static boolean takeProxyRequest(boolean homeCurrent) {
        if (!proxyRequested || !homeCurrent) return false;
        proxyRequested = false;
        return true;
    }










    private static void offerProxy(Minecraft mc, JoinMultiplayerScreen screen) {
        var existing = proxyButton.get();
        if (existing != null && screen.children().contains(existing)) return;
        mc.execute(() -> {
            if (Minecraft.getInstance().gui.screen() != screen) return;
            var shown = proxyButton.get();
            if (shown != null && screen.children().contains(shown)) return;
            try {
                if (addWidget == null) {
                    for (var method : Screen.class.getDeclaredMethods())
                        if (method.getName().equals("addRenderableWidget") && method.getParameterCount() == 1)
                            addWidget = method;
                    if (addWidget == null) return;
                    addWidget.setAccessible(true);
                }
                var label = Component.literal(proxyLabel());
                var button = net.minecraft.client.gui.components.Button.builder(label, pressed -> {
                    Minecraft client = Minecraft.getInstance();
                    if (home == null || client.gui.screen() != screen) return;
                    proxyReturn = screen;
                    proxyRequested = true;
                    client.gui.setScreen(home);
                }).bounds(screen.width - 76, 6, 70, 20).build();
                addWidget.invoke(screen, button);
                proxyButton = new java.lang.ref.WeakReference<>(button);
            } catch (ReflectiveOperationException | RuntimeException error) {
                System.err.println("[onyx] Multiplayer proxy button unavailable: " + error);
                addWidget = null;
            }
        });
    }

    public static int[] drainEvents() {
        if (owner == null) return new int[0];
        int[] result = owner.events.stream().mapToInt(Integer::intValue).toArray();
        owner.events.clear();
        return result;
    }


    public static void homeAction(int action) {
        if (action < 1 || action > 5) return;
        Minecraft.getInstance().execute(() -> {
            Minecraft mc = Minecraft.getInstance();
            MenuScreen parent = homeShowing(mc.gui.screen());
            if (parent == null) return;
            switch (action) {
                case 1 -> mc.gui.setScreen(new SelectWorldScreen(parent));
                case 2 -> mc.gui.setScreen(mc.options.skipMultiplayerWarning
                    ? new JoinMultiplayerScreen(parent) : new SafetyScreen(parent));
                case 3 -> mc.gui.setScreen(new OptionsScreen(parent, mc.options, false));
                case 5 -> {

                    Screen back = proxyReturn;
                    proxyReturn = null;
                    if (back != null) mc.gui.setScreen(back);
                }
                default -> mc.stop();
            }
        });
    }



    @SuppressWarnings({"rawtypes", "unchecked"})






    private static double[] headFace(net.minecraft.client.model.Model<?> model) {
        final double[][] found = new double[1][];
        final double[] best = {-1, 0};
        model.root().visit(new com.mojang.blaze3d.vertex.PoseStack(), (pose, path, index, cube) -> {
            final String name = path.toLowerCase(java.util.Locale.ROOT);



            final double rank = name.endsWith("/head") ? 2 : name.contains("head") ? 1 : 0;
            for (var polygon : cube.polygons) {
                if (polygon == null || polygon.normal().z() > -0.5f) continue;
                double u0 = Double.MAX_VALUE, v0 = Double.MAX_VALUE, u1 = -Double.MAX_VALUE, v1 = -Double.MAX_VALUE;
                for (var vertex : polygon.vertices()) {
                    u0 = Math.min(u0, vertex.u()); u1 = Math.max(u1, vertex.u());
                    v0 = Math.min(v0, vertex.v()); v1 = Math.max(v1, vertex.v());
                }
                final double area = (u1 - u0) * (v1 - v0);
                if (!(area > 0) || rank < best[0] || (rank == best[0] && area <= best[1])) continue;
                best[0] = rank; best[1] = area;
                found[0] = new double[]{u0, v0, u1, v1,
                    (cube.maxX - cube.minX) / Math.max(0.001, cube.maxY - cube.minY)};
            }
        });
        return found[0];
    }

    public static Object[] targetSnapshot(Object entity) {
        Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread() || !(entity instanceof net.minecraft.world.entity.LivingEntity living)
                || mc.level == null || living.level() != mc.level) return null;
        float partial = mc.getDeltaTracker().getGameTimeDeltaPartialTick(false);
        net.minecraft.resources.Identifier texture = null;
        double[] face = null;
        boolean player = living instanceof net.minecraft.client.player.AbstractClientPlayer;
        if (living instanceof net.minecraft.client.player.AbstractClientPlayer avatar) {
            texture = avatar.getSkin().body().texturePath();
        } else {
            var renderer = mc.getEntityRenderDispatcher().getRenderer(living);
            if (renderer instanceof net.minecraft.client.renderer.entity.LivingEntityRenderer body) {


                var state = (net.minecraft.client.renderer.entity.state.LivingEntityRenderState) body.createRenderState();
                body.extractRenderState(living, state, partial);
                texture = body.getTextureLocation(state);
                face = headFace(body.getModel());
            }
        }

        if (face == null) face = new double[]{0.125, 0.125, 0.25, 0.25, 1};
        long view = 0;
        if (texture != null) {
            var gpu = mc.getTextureManager().getTexture(texture).getTextureView();
            if (gpu instanceof com.mojang.blaze3d.vulkan.VulkanGpuTextureView vulkan && !gpu.isClosed())
                view = vulkan.vkImageView();
        }
        var self = mc.player;
        return new Object[]{new double[]{living.getId(), living.getHealth(), living.getMaxHealth(),
                living.hurtTime, partial, player ? 1 : 0, living.isRemoved() ? 1 : 0,
                living.isAlive() ? 1 : 0, living.getAbsorptionAmount(),
                self == null ? 0 : self.getHealth(), self == null ? 0 : self.getMaxHealth(),
                self == null ? 0 : self.getAbsorptionAmount(),
                face[0], face[1], face[2], face[3], face[4]},
                (living instanceof net.minecraft.world.entity.player.Player avatar
                    ? avatar.getGameProfile().name() : living.getName().getString(64))
                    .getBytes(java.nio.charset.StandardCharsets.UTF_8), new long[]{view},
                texture == null ? new byte[0] : texture.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8),
                (living.getDisplayName() == null ? "" : living.getDisplayName().getString(256))
                    .getBytes(java.nio.charset.StandardCharsets.UTF_8)};
    }






    public static int combatState(int id) {
        Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread() || mc.level == null || mc.player == null) return 0;
        if (!mc.player.isAlive() || mc.player.getHealth() <= 0) return 0;
        var entity = mc.level.getEntity(id);
        if (entity == null) return 1;
        return entity instanceof net.minecraft.world.entity.LivingEntity living
            && living.isAlive() && living.getHealth() > 0 ? 1 : 0;
    }



    public static long targetTexture(String key) {
        Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread() || mc.level == null || key == null) return 0;
        var texture = net.minecraft.resources.Identifier.tryParse(key);
        if (texture == null) return 0;
        var gpu = mc.getTextureManager().getTexture(texture).getTextureView();
        return gpu instanceof com.mojang.blaze3d.vulkan.VulkanGpuTextureView vulkan && !gpu.isClosed()
            ? vulkan.vkImageView() : 0;
    }


    public static final int EFFECT_STRIDE = 11;
    public static final int MAX_EFFECTS = 32;







    public static Object[] effectsSnapshot() {
        Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread() || mc.level == null || mc.player == null) return null;
        net.minecraft.client.renderer.texture.TextureAtlas atlas = null;
        try {
            atlas = mc.getAtlasManager().getAtlasOrThrow(net.minecraft.data.AtlasIds.GUI);
        } catch (RuntimeException missing) {

        }
        long view = 0;
        if (atlas != null && atlas.getTextureView() instanceof com.mojang.blaze3d.vulkan.VulkanGpuTextureView vulkan
                && !vulkan.isClosed())
            view = vulkan.vkImageView();
        float rate = mc.level.tickRateManager().tickrate();
        if (!(rate > 0)) rate = 20;
        var shown = new ArrayList<net.minecraft.world.effect.MobEffectInstance>();
        for (var instance : mc.player.getActiveEffects()) {
            if (instance.showIcon()) shown.add(instance);
            if (shown.size() == MAX_EFFECTS) break;
        }
        double[] rows = new double[shown.size() * EFFECT_STRIDE];
        byte[][] names = new byte[shown.size()][];
        for (int i = 0; i < shown.size(); i++) {
            var instance = shown.get(i);
            var holder = instance.getEffect();
            var effect = holder.value();
            int at = i * EFFECT_STRIDE;
            rows[at] = net.minecraft.core.registries.BuiltInRegistries.MOB_EFFECT.getId(effect);
            rows[at + 1] = instance.getAmplifier();
            rows[at + 2] = instance.isInfiniteDuration() ? 0 : instance.getDuration() / rate;
            rows[at + 3] = instance.isInfiniteDuration() ? 1 : 0;
            rows[at + 4] = instance.isAmbient() ? 1 : 0;
            rows[at + 5] = effect.isBeneficial() ? 1 : 0;
            if (atlas != null) {
                var sprite = atlas.getSprite(net.minecraft.client.gui.Hud.getMobEffectSprite(holder));
                if (sprite != null && sprite != atlas.missingSprite()) {
                    rows[at + 6] = sprite.getU0();
                    rows[at + 7] = sprite.getV0();
                    rows[at + 8] = sprite.getU1();
                    rows[at + 9] = sprite.getV1();
                    rows[at + 10] = 1;
                }
            }
            names[i] = effect.getDisplayName().getString(64).getBytes(java.nio.charset.StandardCharsets.UTF_8);
        }
        return new Object[]{rows, names, new long[]{view}};
    }


    public static void requestClose() {
        Minecraft.getInstance().execute(() -> {
            closedByRequest = true;
            if (active != null) {
                active.onClose();
                active = null;
            }

            Minecraft mc = Minecraft.getInstance();
            if (home != null && mc.gui.screen() == home) mc.gui.setScreen(new TitleScreen());
            home = null;
            owner = null;
        });
    }


    private static native void unloadNow();


    public static void requestUnload() {
        Minecraft.getInstance().execute(() -> {

            try { forgetChat(); } catch (Throwable ignored) {}
            unloadNow();
        });
    }


    private static final String CHAT_PREFIX = "✦ [Onyx] ";




    private static void forgetChat() throws ReflectiveOperationException {
        var chat = Minecraft.getInstance().gui.hud.getChat();
        var field = net.minecraft.client.gui.components.ChatComponent.class.getDeclaredField("allMessages");
        field.setAccessible(true);
        @SuppressWarnings("unchecked")
        var messages = (java.util.List<net.minecraft.client.multiplayer.chat.GuiMessage>) field.get(chat);
        messages.removeIf(message -> message.content().getString().startsWith(CHAT_PREFIX));
        var recent = chat.getRecentChat();
        var kept = new ArrayList<String>();
        for (String line : recent) if (!line.stripLeading().startsWith(".")) kept.add(line);
        if (kept.size() != recent.size()) {
            recent.clear();
            recent.addAll(kept);
        }

        chat.rescaleChat();
    }

    private void event(int type, int code, boolean down, int modifiers) {
        if (!minecraft.getWindow().isFocused() || minecraft.gui.overlay() != null) return;

        if (events.size() >= 1024) {
            onClose();
            return;
        }
        events.add(type); events.add(code); events.add(down ? 1 : 0); events.add(modifiers);
    }
    public static volatile boolean inventoryEditor;
    @Override public boolean keyPressed(KeyEvent event) {


        if (event.key() == 256 && !isHome && !inventoryEditor) onClose();
        else if (event.key() != 344) event(1, event.key(), true, event.modifiers());
        return true;
    }
    @Override public boolean keyReleased(KeyEvent event) {
        if (event.key() != 344) event(1, event.key(), false, event.modifiers());
        return true;
    }
    @Override public boolean charTyped(CharacterEvent event) {
        event(2, event.codepoint(), true, 0);
        return true;
    }
    @Override public boolean mouseClicked(MouseButtonEvent event, boolean doubleClick) {
        event(0, event.button(), true, event.modifiers());
        return true;
    }
    @Override public boolean mouseReleased(MouseButtonEvent event) {
        event(0, event.button(), false, event.modifiers());
        return true;
    }
    @Override public boolean mouseDragged(MouseButtonEvent event, double dx, double dy) { return true; }
    @Override public boolean mouseScrolled(double x, double y, double dx, double dy) {
        if (minecraft.getWindow().isFocused() && minecraft.gui.overlay() == null) {
            wheelX += dx;
            wheelY += dy;
        }
        return true;
    }
    @Override public void onClose() {
        if (isHome) return;
        if (minecraft.gui.screen() == this) minecraft.gui.setScreen(previous);
    }
    @Override public void removed() { events.clear(); wheelX = wheelY = 0; }
    @Override public boolean isPauseScreen() { return false; }
    @Override protected void extractBlurredBackground(GuiGraphicsExtractor graphics) {



    }
    @Override protected void extractMenuBackground(GuiGraphicsExtractor graphics) {



    }
    @Override public void extractRenderState(GuiGraphicsExtractor graphics, int x, int y, float delta) {

    }
}
