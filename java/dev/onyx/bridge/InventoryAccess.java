package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.inventory.InventoryScreen;
import net.minecraft.core.component.DataComponents;
import net.minecraft.resources.ResourceKey;
import net.minecraft.tags.ItemTags;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.inventory.InventoryMenu;
import net.minecraft.world.item.*;
import net.minecraft.world.item.component.ItemAttributeModifiers;
import net.minecraft.world.item.enchantment.Enchantment;
import net.minecraft.world.item.enchantment.Enchantments;
import net.minecraft.world.item.enchantment.ItemEnchantments;
import net.minecraft.world.level.block.Blocks;


public class InventoryAccess extends ChestStealerAccess {
    protected InventoryAccess() {}
    public static final int STRIDE=35, SLOT_COUNT=46;
    private static int enchant(ItemStack stack, ResourceKey<Enchantment> key) {
        var ench=stack.getOrDefault(DataComponents.ENCHANTMENTS,ItemEnchantments.EMPTY);
        for(var holder:ench.keySet())if(holder.is(key))return ench.getLevel(holder);
        return 0;
    }
    private static double durability(ItemStack s) {
        return s.isDamageableItem() ? Math.max(0,1.0-(double)s.getDamageValue()/s.getMaxDamage()) : 1;
    }

    public static double[] imScores(ItemStack s) {
        double[] out=new double[STRIDE];
        if(s.isEmpty())return out;
        out[27]=1;
        var attributes=s.getOrDefault(DataComponents.ATTRIBUTE_MODIFIERS,ItemAttributeModifiers.EMPTY);
        double tie=durability(s)*.01+enchant(s,Enchantments.UNBREAKING)*.02+enchant(s,Enchantments.MENDING)*.03;
        int sharp=enchant(s,Enchantments.SHARPNESS);
        double baseDamage=attributes.compute(Attributes.ATTACK_DAMAGE,1,EquipmentSlot.MAINHAND);
        double damage=baseDamage+(sharp>0?.5*sharp+.5:0);


        double weapon=1+damage+baseDamage*.001+enchant(s,Enchantments.FIRE_ASPECT)*.0001+tie*.0001;
        var tool=s.get(DataComponents.TOOL);
        double mining=1;
        if(tool!=null) {
            for(var rule:tool.rules())mining=Math.max(mining,rule.speed().orElse(tool.defaultMiningSpeed()));
            int efficiency=enchant(s,Enchantments.EFFICIENCY);
            mining+=(efficiency>0?efficiency*efficiency+1:0);


            if(s.is(ItemTags.PICKAXES)) {
                if(tool.isCorrectForDrops(Blocks.DIAMOND_ORE.defaultBlockState()))mining+=20;
                if(tool.isCorrectForDrops(Blocks.ANCIENT_DEBRIS.defaultBlockState()))mining+=20;
            }
            mining+=enchant(s,Enchantments.FORTUNE)*.1+enchant(s,Enchantments.SILK_TOUCH)*.1+tie;
        }
        if(s.is(ItemTags.SWORDS))out[2]=weapon;
        if(s.is(ItemTags.AXES))out[3]=weapon+mining*.1;
        if(s.is(ItemTags.PICKAXES))out[4]=mining;
        if(s.is(Items.SHEARS))out[5]=mining;
        if(s.is(Items.SNOWBALL))out[6]=s.getCount();
        if(s.is(Items.FISHING_ROD))out[7]=1+enchant(s,Enchantments.LUCK_OF_THE_SEA)+enchant(s,Enchantments.LURE)+tie;
        if(s.is(Items.GOLDEN_APPLE)||s.is(Items.ENCHANTED_GOLDEN_APPLE))out[8]=(s.is(Items.ENCHANTED_GOLDEN_APPLE)?1000:0)+s.getCount();

        if(s.getItem() instanceof BlockItem blockItem
                && blockItem.getBlock().defaultBlockState().isCollisionShapeFullBlock(
                    net.minecraft.world.level.EmptyBlockGetter.INSTANCE,net.minecraft.core.BlockPos.ZERO))out[9]=(s.is(Items.ICE)||s.is(Items.PACKED_ICE)||s.is(Items.BLUE_ICE)?100000:0)+s.getCount();
        if(s.is(Items.BOW))out[10]=1+enchant(s,Enchantments.POWER)*2+enchant(s,Enchantments.FLAME)*.5+enchant(s,Enchantments.INFINITY)*.3+tie;
        if(s.is(Items.CROSSBOW))out[11]=1+enchant(s,Enchantments.QUICK_CHARGE)*2+enchant(s,Enchantments.MULTISHOT)+enchant(s,Enchantments.PIERCING)*.3+tie;
        if(s.is(Items.TRIDENT))out[12]=weapon+enchant(s,Enchantments.IMPALING)*.5+enchant(s,Enchantments.LOYALTY)*.1;
        if(s.is(Items.MACE))out[13]=weapon+enchant(s,Enchantments.DENSITY)*.5+enchant(s,Enchantments.BREACH)*.3;
        if(s.is(ItemTags.SHOVELS))out[14]=mining;
        if(s.is(ItemTags.HOES))out[15]=mining;
        if(s.is(Items.ENDER_PEARL))out[16]=s.getCount();
        if(s.is(Items.SHIELD))out[17]=1+tie;
        var food=s.get(DataComponents.FOOD);
        if(food!=null)out[18]=food.nutrition()+food.saturation()+s.getCount()*.001;
        if(s.is(ItemTags.SPEARS))out[21]=weapon;
        if(s.is(Items.EGG)||s.is(Items.BLUE_EGG)||s.is(Items.BROWN_EGG))out[22]=s.getCount();
        if(out[2]>0 || out[3]>0 || out[12]>0 || out[13]>0 || out[21]>0 || s.has(DataComponents.WEAPON))out[19]=weapon;
        out[19]=Math.max(out[19],Math.max(out[10],out[11]));
        if(tool!=null && out[2]==0 && out[21]==0)out[20]=mining;
        var equip=s.get(DataComponents.EQUIPPABLE);
        if(equip!=null) {


            var slot=equip.slot();
            int a=slot==EquipmentSlot.HEAD?23:slot==EquipmentSlot.CHEST?24
                :slot==EquipmentSlot.LEGS?25:slot==EquipmentSlot.FEET?26:-1;
            double defense=attributes.compute(Attributes.ARMOR,0,equip.slot());
            if(a>=0 && defense>0) {
                double toughness=attributes.compute(Attributes.ARMOR_TOUGHNESS,0,equip.slot());
                out[a]=(defense+toughness*.5)*(1+enchant(s,Enchantments.PROTECTION)*.08)
                    +enchant(s,Enchantments.FIRE_PROTECTION)*.05+enchant(s,Enchantments.BLAST_PROTECTION)*.05
                    +enchant(s,Enchantments.PROJECTILE_PROTECTION)*.05+enchant(s,Enchantments.FEATHER_FALLING)*.1+tie;
            }
        }
        return out;
    }
    public static Object imCatalogue() {
        var registry=net.minecraft.core.registries.BuiltInRegistries.ITEM;
        var rows=new java.util.ArrayList<String>();
        for(var item:registry)if(item!=Items.AIR)rows.add(registry.getId(item)+"\t"+registry.getKey(item)+"\t"
            +net.minecraft.network.chat.Component.translatable(item.getDescriptionId()).getString());
        return rows.toArray(String[]::new);
    }
    private static boolean holdOpen;
    private static long holdAt;
    public static void imHoldOpen(boolean hold) {holdOpen=hold;holdAt=System.nanoTime();}
    public static boolean imCloseAllowed(Object screen) {
        var mc=Minecraft.getInstance();
        return !NativeBridge.enabled || !holdOpen || System.nanoTime()-holdAt>250_000_000L
            || !(screen instanceof InventoryScreen) || mc==null || mc.gui.screen()!=screen
            || mc.player==null || mc.player.containerMenu!=mc.player.inventoryMenu;
    }
    public static void imClose() {if(menu()!=null)Minecraft.getInstance().player.closeContainer();}
    private static InventoryMenu menu() {
        Minecraft mc=Minecraft.getInstance();
        if(mc==null || mc.player==null || mc.level==null || mc.gameMode==null || mc.player.isSpectator()
                || !(mc.gui.screen() instanceof InventoryScreen screen)
                || screen.getMenu()!=mc.player.inventoryMenu || mc.player.containerMenu!=mc.player.inventoryMenu
                || !mc.player.inventoryMenu.getCarried().isEmpty()
                || !csMouseReleased())return null;
        return mc.player.inventoryMenu;
    }

    public static int[] imStackGroups(ItemStack[] stacks) {
        int[] groups=new int[stacks.length];
        for(int i=0;i<stacks.length;i++) {
            if(stacks[i].isEmpty() || !stacks[i].isStackable() || stacks[i].has(DataComponents.EQUIPPABLE))continue;
            groups[i]=i+1;
            for(int j=0;j<i;j++)if(groups[j]>0 && ItemStack.isSameItemSameComponents(stacks[i],stacks[j])) {
                groups[i]=groups[j];break;
            }
        }
        return groups;
    }
    public static int imMergeAmount(ItemStack source,ItemStack target,int limit) {
        if(source.isEmpty() || target.isEmpty() || !source.isStackable() || !target.isStackable()
                || !ItemStack.isSameItemSameComponents(source,target))return 0;
        return Math.max(0,Math.min(source.getCount(),limit-target.getCount()));
    }
    public static boolean imCompassProtected(ItemStack stack,String address) {
        if(!stack.is(Items.COMPASS))return false;
        String host=address.strip().toLowerCase(java.util.Locale.ROOT);
        int port=host.indexOf(':');if(port>=0)host=host.substring(0,port);
        return host.equals("hypixel.net") || host.endsWith(".hypixel.net");
    }
    private static InventoryMenu pendingMenu;
    private static int pendingOrigin=-1,pendingTarget=-1,pendingBuffer=-1,pendingWait,pendingPhase;
    private static ItemStack pendingSourceBefore=ItemStack.EMPTY,pendingTargetBefore=ItemStack.EMPTY,pendingBufferBefore=ItemStack.EMPTY;
    private static void clearRecovery() {
        pendingMenu=null;pendingOrigin=pendingTarget=pendingBuffer=-1;pendingWait=pendingPhase=0;
        pendingSourceBefore=pendingTargetBefore=pendingBufferBefore=ItemStack.EMPTY;
    }
    public static boolean imPending() {return pendingMenu!=null;}
    private static int finishRecovery() {
        boolean moved=!ItemStack.matches(pendingSourceBefore,pendingMenu.getSlot(pendingOrigin).getItem())
            && !ItemStack.matches(pendingTargetBefore,pendingMenu.getSlot(pendingTarget).getItem());
        clearRecovery();return moved?2:3;
    }
    private static int emptyBuffer(InventoryMenu menu) {
        for(int h=0;h<9;h++)if(menu.getSlot(36+h).getItem().isEmpty())return h;
        return -1;
    }
    public static int imRecover(int delay) {return imRecover(delay,true);}

    public static int imRecover(int delay,boolean continueSorting) {
        if(pendingMenu==null)return 0;
        var mc=Minecraft.getInstance();
        if(mc==null || mc.player==null || mc.gameMode==null
                || !(mc.gui.screen() instanceof InventoryScreen screen) || screen.getMenu()!=pendingMenu
                || mc.player.containerMenu!=pendingMenu || mc.player.inventoryMenu!=pendingMenu) {clearRecovery();return 0;}
        if(!pendingMenu.getCarried().isEmpty() || !csMouseReleased()) {clearRecovery();return 3;}
        if(pendingWait<0)pendingWait=Math.clamp(delay,1,10)-1;
        if(pendingWait>0) {pendingWait--;return 1;}
        pendingWait=Math.clamp(delay,1,10)-1;
        var buffer=pendingMenu.getSlot(36+pendingBuffer);
        var original=pendingMenu.getSlot(pendingOrigin);


        if(!ItemStack.matches(original.getItem(),pendingBufferBefore)) {clearRecovery();return 3;}
        if(pendingPhase==0 && continueSorting) {
            if(!ItemStack.matches(buffer.getItem(),pendingSourceBefore)) {clearRecovery();return 3;}
            mc.gameMode.handleContainerInput(pendingMenu.containerId,36+pendingBuffer,0,ContainerInput.QUICK_MOVE,mc.player);
            pendingPhase=1;
            if(pendingBufferBefore.isEmpty() && buffer.getItem().isEmpty())return finishRecovery();
            return 1;
        }

        mc.gameMode.handleContainerInput(pendingMenu.containerId,pendingOrigin,pendingBuffer,ContainerInput.SWAP,mc.player);
        return finishRecovery();
    }
    public static Object imSnapshot() {
        var menu=menu();if(menu==null)return null;
        double[] result=new double[SLOT_COUNT*STRIDE];
        ItemStack[] stacks=new ItemStack[SLOT_COUNT];java.util.Arrays.fill(stacks,ItemStack.EMPTY);
        for(int i=9;i<=44;i++)stacks[i]=menu.getSlot(i).getItem();
        int[] groups=imStackGroups(stacks);
        String address=String.valueOf(GameAccess.serverAddress());
        for(int i=5;i<=44;i++) {
            var slot=menu.getSlot(i);
            double[] scores=imScores(slot.getItem());
            scores[28]=slot.mayPickup(Minecraft.getInstance().player)?1:0;
            scores[29]=groups[i];scores[30]=slot.getItem().getCount();
            scores[31]=slot.getMaxStackSize(slot.getItem());
            scores[32]=net.minecraft.core.registries.BuiltInRegistries.ITEM.getId(slot.getItem().getItem())+1;
            for(int category=2;category<27;category++)scores[33]=Math.max(scores[33],scores[category]);
            scores[33]+=slot.getItem().getCount()*.001;
            scores[34]=imCompassProtected(slot.getItem(),address)?1:0;
            System.arraycopy(scores,0,result,i*STRIDE,STRIDE);
        }
        return result;
    }

    public static boolean imThrow(int index) {
        var menu=menu();if(menu==null || index<9 || index>44)return false;
        var mc=Minecraft.getInstance();var slot=menu.getSlot(index);
        if(!slot.hasItem() || !slot.mayPickup(mc.player)
                || imCompassProtected(slot.getItem(),String.valueOf(GameAccess.serverAddress())))return false;
        int before=slot.getItem().getCount();
        mc.gameMode.handleContainerInput(menu.containerId,index,1,ContainerInput.THROW,mc.player);
        return menu.getCarried().isEmpty() && slot.getItem().getCount()<before;
    }

    public static boolean imMerge(int from,int to) {
        var menu=menu();return menu!=null && imMerge(from,to,emptyBuffer(menu));
    }
    public static boolean imMerge(int from,int to,int buffer) {
        var menu=menu();if(menu==null || from<9 || from>44 || to<9 || to>44 || from==to)return false;
        var mc=Minecraft.getInstance();var source=menu.getSlot(from);var target=menu.getSlot(to);
        var stack=source.getItem();var other=target.getItem();
        if(stack.has(DataComponents.EQUIPPABLE) || !source.mayPickup(mc.player) || !target.mayPickup(mc.player)
                || imMergeAmount(stack,other,target.getMaxStackSize(other))<=0)return false;
        var beforeSource=stack.copy();var beforeTarget=other.copy();
        if(from>=36 || to>=36) {

            mc.gameMode.handleContainerInput(menu.containerId,from>=36?from:to,0,ContainerInput.QUICK_MOVE,mc.player);
            return !ItemStack.matches(source.getItem(),beforeSource) || !ItemStack.matches(target.getItem(),beforeTarget);
        }
        if(buffer<0 || buffer>8)return false;
        clearRecovery();pendingMenu=menu;pendingOrigin=from;pendingTarget=to;pendingBuffer=buffer;pendingWait=-1;
        pendingSourceBefore=beforeSource;pendingTargetBefore=beforeTarget;pendingBufferBefore=menu.getSlot(36+buffer).getItem().copy();
        mc.gameMode.handleContainerInput(menu.containerId,from,buffer,ContainerInput.SWAP,mc.player);
        if(!ItemStack.matches(menu.getSlot(36+buffer).getItem(),beforeSource))clearRecovery();
        return false;
    }
    public static boolean imMove(int from,int to) {
        var menu=menu();return menu!=null && imMove(from,to,emptyBuffer(menu));
    }

    public static boolean imMove(int from,int to,int buffer) {
        var menu=menu();if(menu==null || from<9 || from>44 || to<5 || to>44 || from==to)return false;
        var mc=Minecraft.getInstance();var source=menu.getSlot(from);var dest=menu.getSlot(to);
        var stack=source.getItem();var displaced=dest.getItem();
        if(stack.isEmpty() || !source.mayPickup(mc.player) || !dest.mayPickup(mc.player)
                || !dest.mayPlace(stack) || (!displaced.isEmpty() && !source.mayPlace(displaced))
                || stack.getCount()>dest.getMaxStackSize(stack)
                || (!displaced.isEmpty() && displaced.getCount()>source.getMaxStackSize(displaced)))return false;
        var sourceBefore=stack.copy();var targetBefore=displaced.copy();
        if(to>=36)mc.gameMode.handleContainerInput(menu.containerId,from,to-36,ContainerInput.SWAP,mc.player);
        else if(from>=36)mc.gameMode.handleContainerInput(menu.containerId,to,from-36,ContainerInput.SWAP,mc.player);
        else if(to>=5 && to<=8 && displaced.isEmpty())
            mc.gameMode.handleContainerInput(menu.containerId,from,0,ContainerInput.QUICK_MOVE,mc.player);
        else if(to>=5 && to<=8 && buffer>=0 && buffer<9)

            mc.gameMode.handleContainerInput(menu.containerId,from,buffer,ContainerInput.SWAP,mc.player);
        else return false;
        return menu.getCarried().isEmpty() && (!ItemStack.matches(sourceBefore,source.getItem())
            || !ItemStack.matches(targetBefore,dest.getItem()));
    }
}
