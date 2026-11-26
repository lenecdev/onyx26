package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.inventory.ContainerScreen;
import net.minecraft.client.input.KeyEvent;
import net.minecraft.client.input.MouseButtonEvent;
import net.minecraft.client.renderer.state.gui.GuiRenderState;
import net.minecraft.core.component.DataComponents;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.network.chat.Component;
import net.minecraft.network.chat.Style;
import net.minecraft.network.chat.TextColor;
import net.minecraft.world.inventory.ChestMenu;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.component.DyedItemColor;
import net.minecraft.world.item.component.ItemLore;
import org.joml.Matrix3x2fStack;
import java.util.ArrayList;
import java.util.Locale;
import java.util.Optional;














public final class HypixelGuiAccess {
    private HypixelGuiAccess() {}

    private static volatile boolean enabled, everywhere;
    private static volatile int vanillaKey = -1;

    private static volatile boolean holdEscape;

    private static volatile boolean lite;
    private static volatile long configured;
    private static final long STALE_NANOS = 250_000_000L;


    public static final int HEADER = 24;

    public static final int SLOT_STRIDE = 4;

    public static final int TEXT_STRIDE = 3;
    private static final int FOIL = 1, DYED = 2;

    private static final ArrayList<Integer> events = new ArrayList<>();
    private static double wheel;
    private static long version;
    private static int cachedContainer = -1;
    private static ItemStack[] seen = new ItemStack[0];



    private static int[] seenCounts = new int[0];
    private static Component seenTitle;
    private static int[] slotData = new int[0];
    private static String[] textData = new String[0];


    public static void configure(boolean on, boolean anywhere, int key, boolean escape, boolean hotkeysOnly) {
        enabled = on;
        holdEscape = escape;
        lite = hotkeysOnly;
        everywhere = anywhere;
        vanillaKey = key;
        configured = System.nanoTime();
        if (!on) clearInput();
    }


    static boolean active(Object screen) {
        if (!enabled || !(screen instanceof ContainerScreen chest) || screen.getClass() != ContainerScreen.class)
            return false;
        if (System.nanoTime() - configured > STALE_NANOS) return false;
        if (!(chest.getMenu() instanceof ChestMenu menu) || !shop(chest.getTitle(), menu)) return false;

        if (lite && plain(chest.getTitle().getString()).equals("adding to quick buy")) return false;
        return everywhere || String.valueOf(GameAccess.serverAddress()).contains("hypixel");
    }


    public static boolean replaced(Object screen) {
        if (lite || !active(screen)) return false;
        Minecraft mc = Minecraft.getInstance();
        int key = vanillaKey;
        long handle = mc.getWindow().handle();
        if (key > 0 && handle != 0 && org.lwjgl.glfw.GLFW.glfwGetKey(handle, key) == org.lwjgl.glfw.GLFW.GLFW_PRESS)
            return false;
        return true;
    }







    private static final java.util.Set<String> SHOP_TITLES = java.util.Set.of(
        "quick buy", "blocks", "melee", "armor", "tools", "ranged", "potions", "utility", "rotating items");

    static boolean shop(Component title, ChestMenu menu) {
        if (title == null) return false;
        String name = plain(title.getString());


        if (name.equals("adding to quick buy")) return true;
        if (!SHOP_TITLES.contains(name)) return false;
        if (menu.getRowCount() < 5 || menu.slots.isEmpty()) return false;
        ItemStack first = menu.getSlot(0).getItem();
        return first.isEmpty() || plain(first.getHoverName().getString()).equals("quick buy");
    }


    static String plain(String text) {
        return text.replaceAll("\u00a7.", "").replaceAll("[^\\p{L}\\p{N} &'-]", "").strip().toLowerCase(Locale.ROOT);
    }








    private static int purchases, refusals;
    private static Object newestSeen;
    private static java.lang.reflect.Field chatMessages;

    private static void readChat(Minecraft mc) {
        try {
            if (chatMessages == null) {
                chatMessages = net.minecraft.client.gui.components.ChatComponent.class.getDeclaredField("allMessages");
                chatMessages.setAccessible(true);
            }
            @SuppressWarnings("unchecked")
            var messages = (java.util.List<net.minecraft.client.multiplayer.chat.GuiMessage>)
                chatMessages.get(mc.gui.hud.getChat());
            if (messages.isEmpty()) { newestSeen = null; return; }
            Object newest = messages.get(0);
            if (newestSeen == null) { newestSeen = newest; return; }
            int limit = Math.min(messages.size(), 256), known = -1;
            for (int i = 0; i < limit && known < 0; i++) if (messages.get(i) == newestSeen) known = i;

            if (known < 0) { newestSeen = newest; return; }
            for (int i = 0; i < known; i++) {
                var message = messages.get(i);
                String text = message.content().getString().replaceAll("\u00a7.", "").strip().toLowerCase(Locale.ROOT);
                if (text.startsWith("you purchased")) purchases++;
                else if (text.contains("have enough") || text.contains("not enough")) refusals++;
                else continue;
                log("chat: " + text + " (purchases " + purchases + ", refusals " + refusals + ")");
            }
            newestSeen = newest;
        } catch (ReflectiveOperationException | RuntimeException error) {

        }
    }




    public static boolean hide(Object screen) { return replaced(screen); }

    public static boolean mouse(Object screen, Object event, boolean down) {
        if (!replaced(screen)) return false;
        if (event instanceof MouseButtonEvent button) queue(0, button.button(), down, button.modifiers());
        return true;
    }

    public static boolean drag(Object screen) { return replaced(screen); }

    public static boolean scroll(Object screen, double amount) {
        if (!replaced(screen)) return false;
        synchronized (events) { wheel += amount; }
        return true;
    }






    public static boolean key(Object screen, Object event) {
        if (!(event instanceof KeyEvent key)) return false;


        if (lite && active(screen) && key.key() >= 49 && key.key() <= 57 && (key.modifiers() & (2 | 8)) == 0) {
            queue(1, key.key(), true, key.modifiers());
            return true;
        }
        if (!replaced(screen)) { passed(screen, key.key()); return false; }
        if (key.key() == 256 && !holdEscape) { passed(screen, 256); return false; }
        queue(1, key.key(), true, key.modifiers());
        return true;
    }





    private static int openShop = -1;
    private static String openTitle = "";
    private static String blame;
    private static long blamedAt;


    private static void passed(Object screen, int code) {
        if (openShop < 0 || !(screen instanceof ContainerScreen chest) || chest.getMenu().containerId != openShop)
            return;
        long quiet = (System.nanoTime() - configured) / 1_000_000L;
        int held = vanillaKey;
        long handle = Minecraft.getInstance().getWindow().handle();
        String why = lite ? "hotkeys only"
            : !enabled ? "module off"
            : quiet * 1_000_000L > STALE_NANOS ? "no word from native for " + quiet + " ms"
            : held > 0 && handle != 0 && org.lwjgl.glfw.GLFW.glfwGetKey(handle, held) == org.lwjgl.glfw.GLFW.GLFW_PRESS
                ? "vanilla key held"
            : code == 256 ? "escape, no search to clear" : "not taken as the shop";
        blame("key " + code + " went to the game (" + why + ")");
    }


    static void blame(String what) {
        blame = what;
        blamedAt = System.nanoTime();
    }


    private static void watch(Minecraft mc, ContainerScreen shown) {
        if (shown != null) {
            if (shown.getMenu().containerId != openShop) blame = null;
            openShop = shown.getMenu().containerId;
            openTitle = plain(shown.getTitle().getString());
            return;
        }
        if (openShop < 0) return;

        if (mc.player.containerMenu instanceof ChestMenu menu && menu.containerId == openShop) return;
        Object now = mc.gui.screen();
        String next = now == null ? "no screen" : now.getClass().getSimpleName()
            + (now instanceof ContainerScreen chest ? " '" + plain(chest.getTitle().getString()) + "' window "
                + chest.getMenu().containerId : "");
        long ago = (System.nanoTime() - blamedAt) / 1_000_000L;
        log("shop closed: window " + openShop + " (" + openTitle + "), now " + next + "; "
            + (blame == null ? "nothing on this side closed it -- the server did" : blame + " " + ago + " ms before"));
        openShop = -1;
        blame = null;
    }

    private static void queue(int type, int code, boolean down, int modifiers) {
        synchronized (events) {
            if (events.size() >= 1024) events.clear();
            events.add(type); events.add(code); events.add(down ? 1 : 0); events.add(modifiers);
        }
    }

    private static void clearInput() {
        synchronized (events) { events.clear(); wheel = 0; }
    }














    public static Object[] snapshot() {
        Minecraft mc = Minecraft.getInstance();
        if (mc == null || !mc.isSameThread() || mc.player == null) return null;
        if (!(mc.gui.screen() instanceof ContainerScreen screen) || !(lite ? active(screen) : replaced(screen))) {
            watch(mc, null);
            clearInput();
            return null;
        }
        watch(mc, screen);
        readChat(mc);
        ChestMenu menu = screen.getMenu();
        int count = menu.slots.size();
        boolean changed = menu.containerId != cachedContainer || seen.length != count
            || seenTitle != screen.getTitle();
        if (!changed)
            for (int i = 0; i < count; i++)
                if (menu.getSlot(i).getItem() != seen[i] || menu.getSlot(i).getItem().getCount() != seenCounts[i]) {
                    changed = true;
                    break;
                }
        if (changed) rebuild(screen, menu, count);
        var window = mc.getWindow();
        double x = 0, y = 0;
        if (window.getScreenWidth() > 0 && window.getScreenHeight() > 0) {
            x = mc.mouseHandler.xpos() * window.getWidth() / window.getScreenWidth();
            y = mc.mouseHandler.ypos() * window.getHeight() / window.getScreenHeight();
        }
        long handle = window.handle();
        boolean shift = handle != 0
            && (org.lwjgl.glfw.GLFW.glfwGetKey(handle, 340) == 1 || org.lwjgl.glfw.GLFW.glfwGetKey(handle, 344) == 1);
        int[] drained;
        double scrolled;
        synchronized (events) {
            drained = events.stream().mapToInt(Integer::intValue).toArray();
            events.clear();
            scrolled = wheel;
            wheel = 0;
        }
        double[] header = {menu.containerId, menu.getRowCount(), version, x, y,
            window.isFocused() ? 1 : 0, scrolled, shift ? 1 : 0, count, purchases, refusals,
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.IRON_INGOT),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.GOLD_INGOT),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.DIAMOND),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.EMERALD),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.TERRACOTTA),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.GOLDEN_SWORD),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.CHAINMAIL_BOOTS),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.STONE_PICKAXE),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.BOW),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.BREWING_STAND),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.TNT),
            BuiltInRegistries.ITEM.getId(net.minecraft.world.item.Items.REDSTONE_TORCH), lite ? 1 : 0};
        return new Object[]{header, slotData, textData, drained};
    }

    private static void rebuild(ContainerScreen screen, ChestMenu menu, int count) {
        version++;
        cachedContainer = menu.containerId;
        seenTitle = screen.getTitle();
        if (seen.length != count) { seen = new ItemStack[count]; seenCounts = new int[count]; }
        slotData = new int[count * SLOT_STRIDE];
        textData = new String[1 + count * TEXT_STRIDE];
        textData[0] = encode(screen.getTitle());
        for (int i = 0; i < count; i++) {
            ItemStack stack = menu.getSlot(i).getItem();
            seen[i] = stack;
            seenCounts[i] = stack == null ? 0 : stack.getCount();
            int at = i * SLOT_STRIDE, text = 1 + i * TEXT_STRIDE;
            if (stack == null || stack.isEmpty()) {
                textData[text] = textData[text + 1] = textData[text + 2] = "";
                continue;
            }
            int flags = stack.hasFoil() ? FOIL : 0;
            DyedItemColor dye = stack.get(DataComponents.DYED_COLOR);
            if (dye != null) flags |= DYED;
            slotData[at] = stack.getCount();
            slotData[at + 1] = flags;
            slotData[at + 2] = dye == null ? 0 : dye.rgb();
            slotData[at + 3] = BuiltInRegistries.ITEM.getId(stack.getItem());
            var key = BuiltInRegistries.ITEM.getKey(stack.getItem());
            textData[text] = key == null ? "" : key.getPath();
            textData[text + 1] = encode(stack.getHoverName());
            ItemLore lore = stack.get(DataComponents.LORE);
            if (lore == null || lore.lines().isEmpty()) { textData[text + 2] = ""; continue; }
            StringBuilder lines = new StringBuilder();
            for (Component line : lore.lines()) {
                if (lines.length() > 0) lines.append('\n');
                lines.append(encode(line));
            }
            textData[text + 2] = lines.toString();
        }
    }







    static String encode(Component component) {
        if (component == null) return "";
        StringBuilder out = new StringBuilder();
        component.visit((Style style, String text) -> {
            if (text.isEmpty()) return Optional.empty();
            TextColor color = style.getColor();
            int flags = (style.isBold() ? 1 : 0) | (style.isItalic() ? 2 : 0) | (style.isUnderlined() ? 4 : 0)
                | (style.isStrikethrough() ? 8 : 0) | (style.isObfuscated() ? 16 : 0);
            out.append('\u0001')
               .append(color == null ? "------" : String.format(Locale.ROOT, "%06X", color.getValue() & 0xFFFFFF))
               .append((char) ('0' + flags))
               .append(text.replace('\u0001', ' ').replace('\n', ' '));
            return Optional.empty();
        }, Style.EMPTY);
        return out.toString();
    }

    private static final org.slf4j.Logger LOG = com.mojang.logging.LogUtils.getLogger();


    public static void log(String line) { LOG.info("[Onyx shop] {}", line); }





    private static int dropped;

    public static void click(int containerId, int slot, int button, int mode) {
        Minecraft mc = Minecraft.getInstance();
        if (mc == null || mc.player == null || mc.gameMode == null) return;
        var menu = mc.player.containerMenu;
        if (menu == null || menu.containerId != containerId || slot < 0 || slot >= menu.slots.size()) {
            if (dropped++ % 20 == 0)
                log("click dropped: window " + containerId + " slot " + slot + ", open is "
                    + (menu == null ? "none" : String.valueOf(menu.containerId)) + " (" + dropped + " so far)");
            return;
        }
        ContainerInput input = mode == 1 ? ContainerInput.QUICK_MOVE : mode == 2 ? ContainerInput.CLONE
            : ContainerInput.PICKUP;





        boolean shop = menu instanceof ChestMenu chest && slot < chest.getRowCount() * 9;
        ItemStack ware = shop ? menu.getSlot(slot).getItem() : null;
        ItemStack wareCopy = shop ? ware.copy() : null;
        ItemStack carried = shop ? menu.getCarried().copy() : null;
        mc.gameMode.handleContainerInput(containerId, slot, button, input, mc.player);
        if (shop && !wareCopy.isEmpty()) {
            if (menu.getSlot(slot).getItem() != ware || ware.getCount() != wareCopy.getCount())
                menu.getSlot(slot).set(ware.getCount() == wareCopy.getCount() && ware != menu.getCarried() ? ware : wareCopy);
            menu.setCarried(carried);
        }
    }









    public static void icons(GuiRenderState state, int[] slots, float[] rects) {
        Minecraft mc = Minecraft.getInstance();
        if (mc == null || !mc.isSameThread() || state == null || slots == null || rects == null) return;
        if (!(mc.gui.screen() instanceof ContainerScreen screen) || !replaced(screen)) return;
        if (rects.length < slots.length * 3) return;
        ChestMenu menu = screen.getMenu();
        int scale = Math.max(1, mc.getWindow().getGuiScale());
        GuiGraphicsExtractor graphics = new GuiGraphicsExtractor(mc, state, 0, 0);
        for (int i = 0; i < slots.length; i++) {
            int slot = slots[i];


            ItemStack stack = slot < 0 ? itemStack(-slot - 1)
                : slot < menu.slots.size() ? menu.getSlot(slot).getItem() : null;
            if (stack == null || stack.isEmpty()) continue;
            float x = rects[i * 3] / scale, y = rects[i * 3 + 1] / scale, size = rects[i * 3 + 2] / scale;
            if (!Float.isFinite(x) || !Float.isFinite(y) || !(size > 0)) continue;
            Matrix3x2fStack pose = graphics.pose();
            pose.pushMatrix();
            pose.translate(x, y);
            pose.scale(size / 16.0f, size / 16.0f);
            graphics.item(stack, 0, 0);
            if (slot >= 0) graphics.itemDecorations(mc.font, stack, 0, 0);
            pose.popMatrix();
        }
    }

    private static final java.util.HashMap<Integer, ItemStack> byItem = new java.util.HashMap<>();

    private static ItemStack itemStack(int id) {
        return byItem.computeIfAbsent(id, key -> {
            var item = BuiltInRegistries.ITEM.byId(key);
            return item == null ? ItemStack.EMPTY : new ItemStack(item);
        });
    }
}
