package dev.onyx.bridge;

import net.minecraft.client.*;
import net.minecraft.client.gui.Gui;
import net.minecraft.client.gui.screens.inventory.ContainerScreen;
import net.minecraft.client.multiplayer.*;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.network.chat.Component;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EntityEquipment;
import net.minecraft.world.entity.player.*;
import net.minecraft.world.inventory.*;
import net.minecraft.world.item.*;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.entity.*;
import net.minecraft.world.phys.*;



public class ChestStealerIntegrationTest {
    static final sun.misc.Unsafe unsafe;
    static {try {
        var field=sun.misc.Unsafe.class.getDeclaredField("theUnsafe");field.setAccessible(true);
        unsafe=(sun.misc.Unsafe)field.get(null);
    } catch(Exception e) {throw new ExceptionInInitializerError(e);}}
    static <T> T bare(Class<T> type) throws Exception {return type.cast(unsafe.allocateInstance(type));}
    static void set(Class<?> type,Object target,String field,Object value) throws Exception {
        var f=type.getDeclaredField(field);f.setAccessible(true);f.set(target,value);
    }
    public static class World extends ClientLevel {
        BlockEntity chest;
        World() {super(null,null,null,null,0,0,null,false,0,0);}
        @Override public BlockEntity getBlockEntity(BlockPos pos) {return pos.equals(BlockPos.ZERO)?chest:null;}
    }
    public static class PlayerFixture extends LocalPlayer {
        boolean closed;
        PlayerFixture() {super(null,null,null,null,null,null,false,null);}
        @Override public boolean isSpectator() {return false;}
        @Override public boolean isCreative() {return false;}
        @Override public Inventory getInventory() {return inventory;}
        @Override public void closeContainer() {closed=true;}
    }
    public static class Mode extends MultiPlayerGameMode {
        int clicks,thrown,pickups,swaps;boolean rejectPickups,rejectSwaps,rejectQuickMoves;
        Mode() {super(null,null);}
        @Override public void handleContainerInput(int id,int slot,int button,ContainerInput kind,Player player) {
            if(kind==ContainerInput.THROW) {
                check(button==1,"Disposal must drop the full stack");
                var source=player.containerMenu.getSlot(slot);thrown+=source.getItem().getCount();source.set(ItemStack.EMPTY);return;
            }
            if(kind==ContainerInput.SWAP) {
                swaps++;if(rejectSwaps)return;
                var source=player.containerMenu.getSlot(slot);var other=inventory.getItem(button);
                var moving=source.getItem();source.set(other);inventory.setItem(button,moving);return;
            }
            if(kind==ContainerInput.PICKUP) {
                pickups++;if(rejectPickups && pickups>1)return;
                var menu=player.containerMenu;var source=menu.getSlot(slot);var carried=menu.getCarried();
                if(carried.isEmpty()) {menu.setCarried(source.getItem());source.set(ItemStack.EMPTY);}
                else if(source.getItem().isEmpty() || ItemStack.isSameItemSameComponents(source.getItem(),carried))
                    menu.setCarried(source.safeInsert(carried));
                else {var old=source.getItem();source.set(carried);menu.setCarried(old);}
                return;
            }
            if(kind!=ContainerInput.QUICK_MOVE)throw new AssertionError("Must use vanilla quick move");
            clicks++;if(!rejectQuickMoves)player.containerMenu.quickMoveStack(player,slot);
        }
    }
    static void check(boolean ok,String why) {if(!ok)throw new AssertionError(why);}
    static Minecraft client;
    static PlayerFixture local;
    static Mode input;
    static Inventory inventory;
    static ChestMenu opened;
    public static void prepare() throws Exception {
        Minecraft mc=bare(Minecraft.class);
        set(Minecraft.class,null,"instance",mc);
        var gui=bare(Gui.class);set(Minecraft.class,mc,"gui",gui);
        var mouse=bare(MouseHandler.class);set(Minecraft.class,mc,"mouseHandler",mouse);
        var player=bare(PlayerFixture.class);mc.player=player;
        set(Entity.class,player,"type",net.minecraft.world.entity.EntityTypes.PLAYER);
        set(Entity.class,player,"position",new Vec3(.5,.5,1.5));
        var world=bare(World.class);mc.level=world;
        world.chest=new ChestBlockEntity(BlockPos.ZERO,Blocks.CHEST.defaultBlockState());
        var mode=bare(Mode.class);mc.gameMode=mode;
        var bag=new Inventory(null,new EntityEquipment());
        var menu=ChestMenu.threeRows(1,bag);
        player.containerMenu=menu;
        var screen=new ContainerScreen(menu,bag,Component.translatable("container.chest"));
        mc.hitResult=new BlockHitResult(new Vec3(.5,.5,1),Direction.SOUTH,BlockPos.ZERO,false);
        set(Gui.class,gui,"screen",screen);
        menu.getSlot(4).set(new ItemStack(Items.FLINT_AND_STEEL));
        for(int i=10;i<15;i++)menu.getSlot(i).set(new ItemStack(Items.BEEF));
        menu.getSlot(23).set(new ItemStack(Items.BEEF));
        client=mc;local=player;input=mode;inventory=bag;opened=menu;
    }
    public static void staleButtons() throws Exception {


        set(MouseHandler.class,client.mouseHandler,"isLeftPressed",true);
        set(MouseHandler.class,client.mouseHandler,"isRightPressed",true);
        set(MouseHandler.class,client.mouseHandler,"isMiddlePressed",true);
    }
    public static void carry() {opened.setCarried(new ItemStack(Items.STONE));}
    public static void release() {opened.setCarried(ItemStack.EMPTY);}
    public static void failInventory() {throw new IllegalStateException("inventory fault fixture");}
    public static int clicks() {return input.clicks;}
    public static boolean closed() {return local.closed;}
    public static void empty() {for(int i=0;i<27;i++)opened.getSlot(i).set(ItemStack.EMPTY);}
    public static void full() {for(int i=27;i<opened.slots.size();i++)opened.getSlot(i).set(new ItemStack(Items.STONE,64));}
    public static void shop() throws Exception {
        set(Gui.class,client.gui,"screen",new ContainerScreen(opened,inventory,Component.literal("Shop")));
    }
    public static void button() {
        var control=new ItemStack(Items.PAPER);
        control.set(net.minecraft.core.component.DataComponents.CUSTOM_NAME,Component.literal("Next page"));
        opened.getSlot(26).set(control);
    }
    public static boolean onlyFlintLeft() {
        int count=0;for(int i=0;i<27;i++)if(opened.getSlot(i).hasItem())count++;
        return count==1 && opened.getSlot(4).getItem().is(Items.FLINT_AND_STEEL);
    }
    public static void gear() {
        empty();opened.getSlot(0).set(new ItemStack(Items.IRON_SWORD));
        opened.getSlot(1).set(new ItemStack(Items.NETHERITE_SWORD));
        opened.getSlot(2).set(new ItemStack(Items.DIAMOND_SWORD));
        inventory.setItem(0,new ItemStack(Items.DIAMOND_SWORD));
    }
    public static boolean ironLeft() {return opened.getSlot(0).getItem().is(Items.IRON_SWORD);}
    public static void inventoryScreen() throws Exception {
        prepare();
        var menu=new InventoryMenu(inventory,true,local);
        set(Player.class,local,"inventoryMenu",menu);local.containerMenu=menu;
        var screen=bare(net.minecraft.client.gui.screens.inventory.InventoryScreen.class);
        set(net.minecraft.client.gui.screens.inventory.AbstractContainerScreen.class,screen,"menu",menu);
        set(Gui.class,client.gui,"screen",screen);
        inventory.setItem(9,new ItemStack(Items.BEEF,6));inventory.setItem(10,new ItemStack(Items.GOLDEN_APPLE,3));
    }
    public static void restoreJunk() {inventory.setItem(9,new ItemStack(Items.BEEF,6));}
    public static void cursorRecoveryTest() throws Exception {
        inventoryScreen();
        inventory.setItem(9,new ItemStack(Items.GOLDEN_APPLE,3));inventory.setItem(10,new ItemStack(Items.GOLDEN_APPLE,62));
        check(!InventoryAccess.imMerge(9,10,0) && InventoryAccess.imPending(),"Storage merge stages with a slot swap");
        check(local.containerMenu.getCarried().isEmpty() && input.pickups==0 && input.swaps==1,"Staging never picks up a cursor item");
        int clicks=input.clicks;
        check(InventoryAccess.imRecover(2)==1 && input.clicks==clicks,"Shift click waits configured delay");
        check(InventoryAccess.imRecover(2)==2 && input.clicks==clicks+1,"Shift merge completes after two ticks");
        check(inventory.getItem(9).getCount()==1 && inventory.getItem(10).getCount()==64 && local.containerMenu.getCarried().isEmpty(),"Merge overflow conserved without a cursor");

        inventory.setItem(0,new ItemStack(Items.STONE_SWORD));
        inventory.setItem(9,new ItemStack(Items.GOLDEN_APPLE,3));inventory.setItem(10,new ItemStack(Items.GOLDEN_APPLE,62));
        InventoryAccess.imMerge(9,10,0);
        for(int i=0;i<4;i++) {InventoryAccess.imRecover(2);check(local.containerMenu.getCarried().isEmpty(),"Cursor remains empty each phase");}
        check(inventory.getItem(0).is(Items.STONE_SWORD) && inventory.getItem(10).getCount()==64,"Borrowed hotbar restored");

        inventory.setItem(9,new ItemStack(Items.GOLDEN_APPLE,3));inventory.setItem(10,new ItemStack(Items.GOLDEN_APPLE,62));
        input.rejectQuickMoves=true;InventoryAccess.imMerge(9,10,0);
        int result=0;for(int i=0;i<4;i++)result=InventoryAccess.imRecover(2);
        check(result==3 && inventory.getItem(9).getCount()==3 && inventory.getItem(10).getCount()==62 && inventory.getItem(0).is(Items.STONE_SWORD),"Rejected server operation restored safely");
        input.rejectQuickMoves=false;input.rejectSwaps=true;
        check(!InventoryAccess.imMerge(9,10,0) && !InventoryAccess.imPending(),"Rejected staging does not continue");
        input.rejectSwaps=false;InventoryAccess.imMerge(9,10,0);
        InventoryAccess.imRecover(2,false);check(InventoryAccess.imRecover(2,false)==3,"Disable restores temporary hotbar state");
        check(inventory.getItem(9).getCount()==3 && inventory.getItem(0).is(Items.STONE_SWORD),"Disable conserved items");
        local.containerMenu.setCarried(new ItemStack(Items.STONE,4));
        check(!InventoryAccess.imMerge(9,10,0) && InventoryAccess.imRecover(2)==0 && local.containerMenu.getCarried().getCount()==4,"Manual cursor untouched");
        local.containerMenu.setCarried(ItemStack.EMPTY);
        for(int i=9;i<36;i++)inventory.setItem(i,new ItemStack(Items.STONE,64));
        inventory.setItem(9,new ItemStack(Items.GOLDEN_APPLE,3));inventory.setItem(10,new ItemStack(Items.GOLDEN_APPLE,62));
        InventoryAccess.imMerge(9,10,0);
        for(int i=0;i<4;i++)InventoryAccess.imRecover(2);
        check(inventory.getItem(9).getCount()==1 && inventory.getItem(10).getCount()==64 && inventory.getItem(0).is(Items.STONE_SWORD),"Full storage merge preserves overflow and restores hotbar");
        inventory.setItem(9,new ItemStack(Items.IRON_CHESTPLATE));inventory.setItem(38,new ItemStack(Items.LEATHER_CHESTPLATE));
        check(InventoryAccess.imMove(9,6,0),"Armor stages in hotbar");
        check(InventoryAccess.imMove(36,6,0),"Armor equips by slot swap");
        check(inventory.getItem(38).is(Items.IRON_CHESTPLATE) && inventory.getItem(0).is(Items.LEATHER_CHESTPLATE),"Old armor preserved");
        check(input.pickups==0 && local.containerMenu.getCarried().isEmpty(),"No automatic operation uses PICKUP");
    }
    public static int thrown() {return input.thrown;}
    public static boolean dropResult() {return inventory.getItem(9).isEmpty() && inventory.getItem(10).is(Items.GOLDEN_APPLE);}
    public static void verifyLoot() {
        int beef=0,tools=0;
        for(int i=0;i<36;i++) {var stack=inventory.getItem(i);if(stack.is(Items.BEEF))beef+=stack.getCount();if(stack.is(Items.FLINT_AND_STEEL))tools++;}
        check(beef==6 && tools==1,"Items not conserved");
    }
    public static void run() throws Exception {
        prepare();
        staleButtons();
        var mc=client;var gui=mc.gui;var player=local;var mode=input;var menu=opened;var bag=inventory;
        check(ChestStealerAccess.csMenu()==menu,"Open chest not found");
        check(ChestStealerAccess.csSafe(menu),"Already-open chest without opening callback wrongly rejected");
        check(ChestStealerAccess.csReady(),"Released physical mouse with stale gameplay flags must not block transfer");
        mc.hitResult=BlockHitResult.miss(new Vec3(4,4,4),Direction.UP,new BlockPos(4,4,4));
        check(ChestStealerAccess.csSafe(menu),"Later raycast invalidated open chest");
        while(!ChestStealerAccess.csEmpty(menu)) {
            int slot=ChestStealerAccess.csNext(menu);
            check(slot>=0,"Loot slot missing despite empty inventory");
            check(ChestStealerAccess.csMove(menu,slot),"Actual vanilla quick move failed");
            check(mode.clicks<=7,"Transfer did not converge");
        }
        check(mode.clicks==7,"Expected all seven screenshot stacks to move");
        int beef=0,tools=0;
        for(int i=0;i<36;i++) {var stack=bag.getItem(i);if(stack.is(Items.BEEF))beef+=stack.getCount();if(stack.is(Items.FLINT_AND_STEEL))tools++;}
        check(beef==6 && tools==1,"Items not conserved");
        ChestStealerAccess.csClose(menu);check(player.closed,"Finished chest did not close");
        set(Gui.class,gui,"screen",null);
        set(Minecraft.class,null,"instance",null);
        System.out.println("PASS: actual chest screen, guards, all seven transfers, conservation and closing");
    }
}
