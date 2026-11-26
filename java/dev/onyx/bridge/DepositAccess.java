package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.player.Inventory;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.inventory.ChestMenu;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;
import net.minecraft.world.level.block.entity.BlockEntity;
import net.minecraft.world.level.block.entity.ChestBlockEntity;
import net.minecraft.world.level.block.entity.EnderChestBlockEntity;
import net.minecraft.world.level.block.entity.TrappedChestBlockEntity;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.HitResult;




public class DepositAccess extends BedBreakerAccess {
    protected DepositAccess() {}

    public static Object dpTarget(int containers) {
        Minecraft mc = Minecraft.getInstance();
        if (mc.level == null || !(mc.hitResult instanceof BlockHitResult hit) || hit.getType() != HitResult.Type.BLOCK) return null;
        BlockEntity entity = mc.level.getBlockEntity(hit.getBlockPos());

        int kind = entity instanceof TrappedChestBlockEntity ? 4 : entity instanceof ChestBlockEntity ? 1
            : entity instanceof EnderChestBlockEntity ? 2 : 0;
        return (kind & containers) != 0 ? hit : null;
    }
    public static boolean dpResource(Object stack, int items) {
        ItemStack s = (ItemStack)stack;
        return (items & 1) != 0 && s.is(Items.IRON_INGOT) || (items & 2) != 0 && s.is(Items.GOLD_INGOT)
            || (items & 4) != 0 && s.is(Items.DIAMOND) || (items & 8) != 0 && s.is(Items.EMERALD);
    }
    public static boolean dpHasResources(Object player, int items) {
        Inventory inventory = ((Player)player).getInventory();
        for (int slot = 0; slot < 36; slot++)
            if (dpResource(inventory.getItem(slot), items)) return true;
        return false;
    }

    public static int dpMenu(Object player) {
        return ((Player)player).containerMenu instanceof ChestMenu menu ? menu.containerId : -1;
    }

    public static int dpNextSlot(Object player, int items) {
        if (!(((Player)player).containerMenu instanceof ChestMenu menu)) return -1;
        for (int slot = menu.getRowCount() * 9; slot < menu.slots.size(); slot++)
            if (dpResource(menu.getSlot(slot).getItem(), items)) return slot;
        return -1;
    }

    public static boolean dpQuickMove(Object player, int containerId, int slot) {
        Minecraft mc = Minecraft.getInstance();
        if (mc.gameMode == null || !(((Player)player).containerMenu instanceof ChestMenu menu)
            || menu.containerId != containerId || slot < 0 || slot >= menu.slots.size()) return false;
        ItemStack before = menu.getSlot(slot).getItem();
        int count = before.getCount();
        mc.gameMode.handleContainerInput(containerId, slot, 0, ContainerInput.QUICK_MOVE, (LocalPlayer)player);
        ItemStack after = menu.getSlot(slot).getItem();
        return after != before || after.getCount() != count;
    }







    private static final long ARM_NANOS = 250_000_000L;
    private static int armedContainers, armedItems, wheel;
    private static long armedAt;
    public static void dpArm(int containers, int items) {
        armedContainers = containers;
        armedItems = items;
        armedAt = System.nanoTime();
    }

    public static int dpWheel() { int taken = wheel; wheel = 0; return taken; }





    private static boolean locked;
    private static long lockedAt;
    public static void dpLock(boolean on) { locked = on; lockedAt = System.nanoTime(); }







    public static boolean dpSlotAllowed(Object inventory, int slot) {
        try {
            Minecraft mc = Minecraft.getInstance();
            if (mc.player == null || inventory != mc.player.getInventory()) return true;
            long now = System.nanoTime();
            if (locked && now - lockedAt <= ARM_NANOS) return false;
            if (armedContainers != 0 && now - armedAt <= ARM_NANOS && slot != mc.player.getInventory().getSelectedSlot()
                    && dpTarget(armedContainers) != null && dpHasResources(mc.player, armedItems)) {
                wheel++;
                return false;
            }
        } catch (Throwable error) {
            locked = false;
            armedContainers = 0;
            NativeBridge.warnOnce("[onyx] Deposit slot lock unavailable: ", error);
        }
        return true;
    }







    private static int synced;
    public static void dpSynced() { synced++; }
    public static int dpSyncCount() { return synced; }






    private static boolean silent;
    private static long silentAt;
    private static int silentMenu = -1;
    public static void dpSilent(boolean on) { silent = on; silentAt = System.nanoTime(); }

    public static void dpShow(Object gui, Object screen) {
        try {
            if (silent && System.nanoTime() - silentAt <= ARM_NANOS
                    && screen instanceof net.minecraft.client.gui.screens.inventory.AbstractContainerScreen<?> shown
                    && shown.getMenu() instanceof ChestMenu menu) {
                silentMenu = menu.containerId;
                return;
            }
        } catch (Throwable error) {
            silent = false;
            NativeBridge.warnOnce("[onyx] Silent deposit unavailable: ", error);
        }
        silentMenu = -1;
        ((net.minecraft.client.gui.Gui)gui).setScreen((net.minecraft.client.gui.screens.Screen)screen);
    }

    public static boolean dpSilentOpen(Object player) {
        if (silentMenu >= 0 && ((Player)player).containerMenu instanceof ChestMenu menu && menu.containerId == silentMenu) return true;

        silentMenu = -1;
        return false;
    }

    public static int dpSlot(Object player) { return ((Player)player).getInventory().getSelectedSlot(); }
    public static void dpClose(Object player) {
        HypixelGuiAccess.blame("Deposit closed window " + ((Player)player).containerMenu.containerId);
        ((LocalPlayer)player).closeContainer();
    }
}
