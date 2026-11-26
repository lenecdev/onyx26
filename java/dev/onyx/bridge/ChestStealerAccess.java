package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.inventory.ContainerScreen;
import net.minecraft.core.component.DataComponents;
import net.minecraft.network.chat.Component;
import net.minecraft.network.chat.contents.TranslatableContents;
import net.minecraft.world.inventory.ChestMenu;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;
import net.minecraft.world.item.component.ItemLore;
import net.minecraft.world.item.component.CustomData;



public class ChestStealerAccess extends DepositAccess {
    protected ChestStealerAccess() {}
    public static boolean csTitle(Component title, boolean ender, int rows) {
        if(!title.getSiblings().isEmpty() || !title.getStyle().isEmpty()
                || (rows!=3 && (ender || rows!=6)))return false;
        String expected=ender?"container.enderchest":rows==6?"container.chestDouble":"container.chest";
        if(title.getContents() instanceof TranslatableContents text)
            return text.getArgs().length==0 && text.getKey().equals(expected);

        String english=ender?"Ender Chest":rows==6?"Large Chest":"Chest";
        return title.getContents() instanceof net.minecraft.network.chat.contents.PlainTextContents
            && (title.getString().equals(english) || title.getString().equals(Component.translatable(expected).getString()));
    }

    public static boolean csButton(ItemStack stack) {
        if(stack.isEmpty())return false;

        if(!stack.getOrDefault(DataComponents.LORE,ItemLore.EMPTY).lines().isEmpty()
                || !stack.getOrDefault(DataComponents.CUSTOM_DATA,CustomData.EMPTY).isEmpty()
                || stack.has(DataComponents.CUSTOM_MODEL_DATA))return true;
        if(stack.is(Items.BARRIER) || stack.is(Items.STRUCTURE_VOID)
                || stack.is(Items.COMMAND_BLOCK) || stack.is(Items.CHAIN_COMMAND_BLOCK)
                || stack.is(Items.REPEATING_COMMAND_BLOCK))return true;
        var name=stack.get(DataComponents.CUSTOM_NAME);
        if(name!=null) {
            String text=name.getString().toLowerCase(java.util.Locale.ROOT);
            for(String hint:new String[]{"click", "buy", "purchase", "confirm", "cancel", "next page", "previous page", "нажми", "купить", "покуп", "назад", "подтверд", "отмен", "страниц"})
                if(text.contains(hint))return true;
        }
        return false;
    }
    public static boolean csContentsSafe(ChestMenu menu) {
        if(menu.getRowCount()!=3 && menu.getRowCount()!=6)return false;
        for(int i=0;i<menu.getRowCount()*9;i++) {
            var slot=menu.getSlot(i);
            if(slot.isFake() || csButton(slot.getItem()))return false;
        }
        return true;
    }
    public static Object csMenu() {
        Minecraft mc=Minecraft.getInstance();
        if(mc==null || mc.player==null || mc.level==null || mc.gameMode==null || mc.player.isSpectator()
                || !(mc.gui.screen() instanceof ContainerScreen screen)
                || !(mc.player.containerMenu instanceof ChestMenu menu) || screen.getMenu()!=menu)return null;
        return menu;
    }
    public static boolean csSafe(Object expected) {
        if(csMenu()!=expected || !(expected instanceof ChestMenu menu))return false;
        Minecraft mc=Minecraft.getInstance();



        Component title=mc.gui.screen().getTitle();
        return (csTitle(title,false,menu.getRowCount()) || csTitle(title,true,menu.getRowCount()))
            && csContentsSafe(menu);
    }

    public static boolean csReady() {
        Minecraft mc=Minecraft.getInstance();
        if(csMenu()==null || !mc.player.containerMenu.getCarried().isEmpty())return false;
        return csMouseReleased();
    }
    public static boolean csMouseReleased() {
        Minecraft mc=Minecraft.getInstance();



        var window=mc.getWindow();
        long handle=window==null?0:window.handle();
        if(handle!=0)for(int button=0;button<3;button++)
            if(org.lwjgl.glfw.GLFW.glfwGetMouseButton(handle,button)==org.lwjgl.glfw.GLFW.GLFW_PRESS)return false;
        return true;
    }

    public static Object csFilterData(Object expected) {
        if(csMenu()!=expected)return null;
        var mc=Minecraft.getInstance();var menu=(ChestMenu)expected;int chest=menu.getRowCount()*9;
        double[] data=new double[(46+chest)*InventoryAccess.STRIDE];
        for(int row=5;row<46+chest;row++) {
            net.minecraft.world.inventory.Slot slot;
            if(row<9) {if(mc.player.inventoryMenu==null)continue;slot=mc.player.inventoryMenu.getSlot(row);}
            else if(row<45)slot=menu.getSlot(chest+row-9);
            else if(row==45)continue;
            else slot=menu.getSlot(row-46);
            ItemStack stack=slot.getItem();double[] score=InventoryAccess.imScores(stack);
            score[28]=slot.mayPickup(mc.player) && (row<46 || csRoom(menu,stack))?1:0;
            score[30]=stack.getCount();score[32]=net.minecraft.core.registries.BuiltInRegistries.ITEM.getId(stack.getItem())+1;
            System.arraycopy(score,0,data,row*InventoryAccess.STRIDE,InventoryAccess.STRIDE);
        }
        return data;
    }
    public static Object csStack(Object expected,int slot) {
        if(csMenu()!=expected)return ItemStack.EMPTY;
        var menu=(ChestMenu)expected;
        return slot>=0 && slot<menu.getRowCount()*9?menu.getSlot(slot).getItem():ItemStack.EMPTY;
    }
    public static boolean csEmpty(Object expected) {
        if(csMenu()!=expected)return false;
        ChestMenu menu=(ChestMenu)expected;
        for(int i=0;i<menu.getRowCount()*9;i++)if(menu.getSlot(i).hasItem())return false;
        return true;
    }
    public static boolean csRoom(ChestMenu menu,ItemStack stack) {
        for(int i=menu.getRowCount()*9;i<menu.slots.size();i++) {
            var slot=menu.getSlot(i);
            if(!slot.mayPlace(stack))continue;
            var dest=slot.getItem();
            int cap=Math.min(stack.getMaxStackSize(),slot.getMaxStackSize(stack));
            if(cap>0 && (dest.isEmpty() || ItemStack.isSameItemSameComponents(stack,dest) && dest.getCount()<cap))return true;
        }
        return false;
    }
    public static int csNext(Object expected) {
        if(csMenu()!=expected)return -1;
        ChestMenu menu=(ChestMenu)expected;
        for(int i=0;i<menu.getRowCount()*9;i++) {
            var slot=menu.getSlot(i);
            if(slot.hasItem() && slot.mayPickup(Minecraft.getInstance().player) && csRoom(menu,slot.getItem()))return i;
        }
        return -1;
    }
    private static int playerCount(ChestMenu menu,ItemStack stack) {
        int count=0;
        for(int i=menu.getRowCount()*9;i<menu.slots.size();i++) {
            var other=menu.getSlot(i).getItem();
            if(ItemStack.isSameItemSameComponents(stack,other))count+=other.getCount();
        }
        return count;
    }
    public static boolean csMove(Object expected,int index) {
        if(!csSafe(expected) || !csReady())return false;
        ChestMenu menu=(ChestMenu)expected;
        if(index<0 || index>=menu.getRowCount()*9)return false;
        var slot=menu.getSlot(index);
        Minecraft mc=Minecraft.getInstance();
        if(!slot.hasItem() || !slot.mayPickup(mc.player) || !csRoom(menu,slot.getItem()))return false;
        ItemStack before=slot.getItem().copy();
        int owned=playerCount(menu,before);
        mc.gameMode.handleContainerInput(menu.containerId,index,0,ContainerInput.QUICK_MOVE,mc.player);
        return csMenu()==expected && menu.getCarried().isEmpty()
            && (slot.getItem().isEmpty() || ItemStack.isSameItemSameComponents(before,slot.getItem()) && slot.getItem().getCount()<before.getCount())
            && playerCount(menu,before)>owned;
    }
    public static void csClose(Object expected) {
        if(csSafe(expected) && csReady())Minecraft.getInstance().player.closeContainer();
    }
}
