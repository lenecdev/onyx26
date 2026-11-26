package dev.onyx.bridge;

import java.lang.classfile.*;
import java.lang.classfile.instruction.FieldInstruction;
import java.lang.classfile.instruction.InvokeInstruction;
import java.lang.classfile.instruction.ReturnInstruction;
import java.lang.constant.ClassDesc;
import java.lang.constant.MethodTypeDesc;
import static java.lang.constant.ConstantDescs.*;


public final class NativeBridge {
    public static volatile boolean enabled;
    private static final java.util.Set<String> reportedWarnings = new java.util.HashSet<>();
    public static synchronized void warnOnce(String message, Throwable error) {
        if (reportedWarnings.size() < 128 && reportedWarnings.add(message))
            System.err.println(message + error);
    }

    private static final ClassDesc SELF = ClassDesc.of("dev.onyx.bridge.NativeBridge");

    public static final int PAUSE_ICON_BUTTONS = 4;
    private static final String LINEAR_LAYOUT = "net/minecraft/client/gui/layouts/LinearLayout";
    private static final String GUI_RENDERER = "net/minecraft/client/gui/render/GuiRenderer";
    private static final String ADD_CHILD =
        "(Lnet/minecraft/client/gui/layouts/LayoutElement;)Lnet/minecraft/client/gui/layouts/LayoutElement;";
    private static final String FOG_RENDERER = "net/minecraft/client/renderer/fog/FogRenderer";
    private static final String LEVEL_RENDERER = "net/minecraft/client/renderer/LevelRenderer";
    private static final String RENDER_TARGET_NAME = "com/mojang/blaze3d/pipeline/RenderTarget";
    private static final ClassDesc FOG_ACCESS = ClassDesc.of("dev.onyx.bridge.FogAccess");
    private static final ClassDesc FOG_DATA = ClassDesc.of("net.minecraft.client.renderer.fog.FogData");
    private static final ClassDesc GAME_RENDERER = ClassDesc.of("net.minecraft.client.renderer.GameRenderer");
    private static final ClassDesc RENDER_TARGET = ClassDesc.of("com.mojang.blaze3d.pipeline.RenderTarget");
    private static final ClassDesc GAME_RENDER_STATE = ClassDesc.of("net.minecraft.client.renderer.state.GameRenderState");
    private static final ClassDesc LEVEL_RENDER_STATE = ClassDesc.of("net.minecraft.client.renderer.state.level.LevelRenderState");
    private static final ClassDesc CAMERA_RENDER_STATE = ClassDesc.of("net.minecraft.client.renderer.state.level.CameraRenderState");
    private static final ClassDesc MATRIX4F = ClassDesc.of("org.joml.Matrix4f");
    private static final String CAMERA = "net/minecraft/client/Camera";
    private static final ClassDesc CAMERA_ACCESS = ClassDesc.of("dev.onyx.bridge.CameraAccess");




    private static final String ALIGN_METHOD = "alignWithEntity";
    private static final String ENTITY_NAME = "net/minecraft/world/entity/Entity";

    private static final String MOUSE_HANDLER = "net/minecraft/client/MouseHandler";
    private static final String SKY_RENDERER = "net/minecraft/client/renderer/SkyRenderer";
    private static final String CLOUD_RENDERER = "net/minecraft/client/renderer/CloudRenderer";
    private static final ClassDesc SKYBOX_ACCESS = ClassDesc.of("dev.onyx.bridge.SkyboxAccess");






    private static final String[] SKY_METHODS = {
        "renderSkyDisc", "(I)V",
        "renderEndSky", "()V",
        "renderSunriseAndSunset", "(Lcom/mojang/blaze3d/vertex/PoseStack;FI)V",
        "renderSunMoonAndStars", "(Lcom/mojang/blaze3d/vertex/PoseStack;FFFLnet/minecraft/world/level/MoonPhase;FF)V",
        "renderDarkDisc", "()V",
        "renderEndFlash", "(Lcom/mojang/blaze3d/vertex/PoseStack;FFF)V"};
    public static final int SKY_DRAWS = SKY_METHODS.length / 2;
    private static final int SKY_LEADERS = 2;
    private static final String CLOUD_DESCRIPTOR =
        "(ILnet/minecraft/client/CloudStatus;FILnet/minecraft/world/phys/Vec3;JF)V";


    private static int skyMethod(MethodModel method) {
        for (int i = 0; i < SKY_METHODS.length; i += 2)
            if (method.methodName().equalsString(SKY_METHODS[i])
                && method.methodType().equalsString(SKY_METHODS[i + 1])) return i / 2;
        return -1;
    }





    private static final String PACK = "net/minecraft/server/packs/repository/Pack";
    private static final String PACK_RESOURCES = "Lnet/minecraft/server/packs/PackResources;";

    private static byte[] packOpen(ClassFile cf, ClassModel model) {
        int[] sites = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method) || !method.methodName().equalsString("open")
                    || !method.methodType().equalsString("()" + PACK_RESOURCES)) {
                builder.with(element);
                return;
            }
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                mb.transformCode(code, (cb, instruction) -> {
                    if (instruction instanceof ReturnInstruction) {
                        cb.invokestatic(ClassDesc.of("dev.onyx.bridge.LegacyPack"), "wrap",
                            MethodTypeDesc.ofDescriptor("(" + PACK_RESOURCES + ")" + PACK_RESOURCES));
                        sites[0]++;
                    }
                    cb.with(instruction);
                });
            });
        });
        if (sites[0] != 1) throw new IllegalStateException("Expected one Pack.open return, found " + sites[0]);
        return transformed;
    }

    private static final String COMMAND_SUGGESTIONS = "net/minecraft/client/gui/components/CommandSuggestions";







    private static byte[] commandSuggestions(ClassFile cf, ClassModel model) {
        ClassDesc owner = ClassDesc.of("net.minecraft.client.gui.components.CommandSuggestions");
        ClassDesc editBox = ClassDesc.of("net.minecraft.client.gui.components.EditBox");
        int[] sites = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method)) { builder.with(element); return; }
            boolean allowed = method.methodName().equalsString("hasAllowedInput") && method.methodType().equalsString("()Z");
            boolean usage = method.methodName().equalsString("extractUsage")
                && method.methodType().equalsString("(Lnet/minecraft/client/gui/GuiGraphicsExtractor;)V");
            if (!allowed && !usage) { builder.with(element); return; }
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }



                boolean[] started = {false};
                mb.transformCode(code, (CodeTransform) (cb, instruction) -> {
                    if (!started[0]) {
                        started[0] = true;
                        Label proceed = cb.newLabel();
                        cb.aload(0).getfield(owner, "input", editBox)
                          .invokevirtual(editBox, "getValue", MethodTypeDesc.of(CD_String))
                          .invokestatic(SELF, "onyxCommand", MethodTypeDesc.of(CD_boolean, CD_String))
                          .ifeq(proceed);
                        if (allowed) cb.iconst_1().ireturn(); else cb.return_();
                        cb.labelBinding(proceed);
                        sites[0]++;
                    }
                    cb.with(instruction);
                });
            });
        });
        if (sites[0] != 2) throw new IllegalStateException("Expected two CommandSuggestions hook sites, found " + sites[0]);
        return transformed;
    }

    private static final String CONTAINER_SCREEN = "net/minecraft/client/gui/screens/inventory/AbstractContainerScreen";
    private static final String CHEST_SCREEN = "net/minecraft/client/gui/screens/inventory/ContainerScreen";
    private static final ClassDesc HYPIXEL_GUI = ClassDesc.of("dev.onyx.bridge.HypixelGuiAccess");
    private static final ClassDesc HAND_ACCESS = ClassDesc.of("dev.onyx.bridge.HandAccess");
    private static final String EXTRACT = "(Lnet/minecraft/client/gui/GuiGraphicsExtractor;IIF)V";







    private static final String[][] CONTAINER_SITES = {
        {"extractRenderState", EXTRACT},
        {"mouseClicked", "(Lnet/minecraft/client/input/MouseButtonEvent;Z)Z"},
        {"mouseReleased", "(Lnet/minecraft/client/input/MouseButtonEvent;)Z"},
        {"mouseDragged", "(Lnet/minecraft/client/input/MouseButtonEvent;DD)Z"},
        {"mouseScrolled", "(DDDD)Z"},
        {"keyPressed", "(Lnet/minecraft/client/input/KeyEvent;)Z"}};

    private static byte[] containerScreen(ClassFile cf, ClassModel model, boolean chest) {
        int[] sites = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method)) { builder.with(element); return; }
            if(!chest && method.methodName().equalsString("onClose") && method.methodType().equalsString("()V")) {
                builder.transformMethod(method,(mb,part)-> {
                    if(!(part instanceof CodeModel code)){mb.with(part);return;}
                    boolean[] first={true};
                    mb.transformCode(code,(cb,instruction)-> {
                        if(first[0]) {
                            first[0]=false;Label proceed=cb.newLabel();
                            cb.aload(0).invokestatic(ClassDesc.of("dev.onyx.bridge.InventoryAccess"),"imCloseAllowed",
                                MethodTypeDesc.of(CD_boolean,CD_Object)).ifne(proceed).return_().labelBinding(proceed);
                        }
                        cb.with(instruction);
                    });
                });
                return;
            }
            int site = -1;
            if (chest) {
                if (method.methodName().equalsString("extractBackground") && method.methodType().equalsString(EXTRACT))
                    site = 0;
            } else {
                for (int i = 0; i < CONTAINER_SITES.length; i++)
                    if (method.methodName().equalsString(CONTAINER_SITES[i][0])
                            && method.methodType().equalsString(CONTAINER_SITES[i][1])) site = i;
            }
            if (site < 0) { builder.with(element); return; }
            final int which = site;
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }



                boolean[] placed = {false};
                mb.transformCode(code, (cb, instruction) -> {
                    if (!placed[0]) {
                        placed[0] = true;
                        Label proceed = cb.newLabel();
                        boolean draw = which == 0;
                        switch (which) {
                            case 0 -> cb.aload(0).invokestatic(HYPIXEL_GUI, "hide",
                                MethodTypeDesc.of(CD_boolean, CD_Object));
                            case 1, 2 -> cb.aload(0).aload(1).loadConstant(which == 1 ? 1 : 0)
                                .invokestatic(HYPIXEL_GUI, "mouse",
                                    MethodTypeDesc.of(CD_boolean, CD_Object, CD_Object, CD_boolean));
                            case 3 -> cb.aload(0).invokestatic(HYPIXEL_GUI, "drag",
                                MethodTypeDesc.of(CD_boolean, CD_Object));

                            case 4 -> cb.aload(0).dload(7).invokestatic(HYPIXEL_GUI, "scroll",
                                MethodTypeDesc.of(CD_boolean, CD_Object, CD_double));
                            default -> cb.aload(0).aload(1).invokestatic(HYPIXEL_GUI, "key",
                                MethodTypeDesc.of(CD_boolean, CD_Object, CD_Object));
                        }
                        cb.ifeq(proceed);
                        if (draw) cb.return_(); else cb.iconst_1().ireturn();
                        cb.labelBinding(proceed);
                        sites[0]++;
                    }
                    cb.with(instruction);
                });
            });
        });
        int expected = chest ? 1 : CONTAINER_SITES.length;
        if (sites[0] != expected)
            throw new IllegalStateException("Expected " + expected + " container screen hook sites, found " + sites[0]);
        return transformed;
    }

    private static final String FEATURE_DISPATCHER = "net/minecraft/client/renderer/feature/FeatureRenderDispatcher";
    private static final String PREPARED_FRAME = FEATURE_DISPATCHER + "$PreparedFrame";









    private static byte[] featureDispatcher(ClassFile cf, ClassModel model) {
        int[] sites = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method) || !method.methodName().equalsString("renderAllFeatures")
                    || !method.methodType().equalsString("(Lnet/minecraft/client/renderer/SubmitNodeStorage;)V")) {
                builder.with(element);
                return;
            }
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                mb.transformCode(code, (cb, instruction) -> {
                    cb.with(instruction);

                    if (instruction instanceof InvokeInstruction call
                            && call.owner().asInternalName().equals(PREPARED_FRAME)
                            && call.name().equalsString("executeAlwaysOnTop") && call.type().equalsString("()V")) {
                        cb.aload(2).invokestatic(HAND_ACCESS, "outline", MethodTypeDesc.of(CD_void, CD_Object));
                        sites[0]++;
                    }
                });
            });
        });
        if (sites[0] != 1) throw new IllegalStateException("Expected one hand outline site, found " + sites[0]);
        return transformed;
    }






    private static byte[] outlineTarget(ClassFile cf, ClassModel model) {
        int[] sites = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method) || !method.methodName().equalsString("entityOutlineTarget")
                    || !method.methodType().equalsString("()Lcom/mojang/blaze3d/pipeline/RenderTarget;")) {
                builder.with(element);
                return;
            }
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                boolean[] placed = {false};
                mb.transformCode(code, (cb, instruction) -> {
                    if (!placed[0]) {
                        placed[0] = true;
                        Label proceed = cb.newLabel();
                        cb.invokestatic(HAND_ACCESS, "outlineTarget", MethodTypeDesc.of(CD_Object))
                          .dup().ifnull(proceed).checkcast(RENDER_TARGET).areturn()
                          .labelBinding(proceed).pop();
                        sites[0]++;
                    }
                    cb.with(instruction);
                });
            });
        });
        if (sites[0] != 1) throw new IllegalStateException("Expected one outline target site, found " + sites[0]);
        return transformed;
    }

    private static final String GUI = "net/minecraft/client/gui/Gui";
    private static final String HUD = "net/minecraft/client/gui/Hud";
    private static final ClassDesc GUI_ANIMATIONS = ClassDesc.of("dev.onyx.bridge.GuiAnimationsAccess");
    private static final ClassDesc GUI_STATUS = ClassDesc.of("dev.onyx.bridge.GuiAnimationsStatus");
    private static final String GUI_RENDER_STATE_NAME = "net/minecraft/client/renderer/state/gui/GuiRenderState";
    private static final ClassDesc GUI_RENDER_STATE = ClassDesc.of("net.minecraft.client.renderer.state.gui.GuiRenderState");
    private static final String EXTRACTOR_TYPE = "Lnet/minecraft/client/gui/GuiGraphicsExtractor;";
    private static final String SCREEN_DESCRIPTOR = "Lnet/minecraft/client/gui/screens/Screen;";
    private static final String ITEM_DESCRIPTOR =
        "(Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/world/item/ItemStack;III)V";
    private static final String MENU_TEXTURE_DESCRIPTOR =
        "(Lnet/minecraft/client/gui/GuiGraphicsExtractor;Lnet/minecraft/resources/Identifier;IIFFII)V";
    private static final String MENU_BLIT_DESCRIPTOR =
        "(Lcom/mojang/blaze3d/pipeline/RenderPipeline;Lnet/minecraft/resources/Identifier;IIFFIIII)V";

    private static final int DIM_SITES = 2;
    private static final String BLIT_SPRITE_DESCRIPTOR =
        "(Lcom/mojang/blaze3d/pipeline/RenderPipeline;Lnet/minecraft/resources/Identifier;IIII)V";















    private static byte[] guiAnimations(ClassFile cf, ClassModel model, String name, byte[] original) {
        try { return guiAnimations(cf, model, name); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] GUI animations left " + name + " alone: ", error);
            return original;
        }
    }


    private static boolean extractsScreen(MethodModel method) {
        return method.code().map(code -> code.elementStream().anyMatch(part ->
            part instanceof InvokeInstruction call && call.owner().asInternalName().equals(SCREEN)
                && call.name().equalsString("extractRenderStateWithTooltipAndSubtitles"))).orElse(false);
    }

    private static byte[] guiAnimations(ClassFile cf, ClassModel model, String name) {
        int[] sites = {0}, returns = {0};
        boolean gui = name.equals(GUI), hud = name.equals(HUD);
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method)) { builder.with(element); return; }
            String methodName = method.methodName().stringValue();
            String type = method.methodType().stringValue();
            boolean setScreen = gui && methodName.equals("setScreen") && type.equals("(" + SCREEN_DESCRIPTOR + ")V");



            boolean extract = gui && extractsScreen(method);
            boolean hotbar = hud && methodName.equals("extractItemHotbar")
                && type.equals("(" + EXTRACTOR_TYPE + "Lnet/minecraft/client/DeltaTracker;)V");
            boolean slot = hud && methodName.equals("extractSlot") && type.equals("(" + EXTRACTOR_TYPE
                + "IILnet/minecraft/client/DeltaTracker;Lnet/minecraft/world/entity/player/Player;"
                + "Lnet/minecraft/world/item/ItemStack;I)V");


            boolean decorations = hud && methodName.equals("extractHotbarAndDecorations")
                && type.equals("(" + EXTRACTOR_TYPE + "Lnet/minecraft/client/DeltaTracker;)V");
            boolean health = hud && methodName.equals("extractPlayerHealth") && type.equals("(" + EXTRACTOR_TYPE + ")V");
            boolean vehicle = hud && methodName.equals("extractVehicleHealth") && type.equals("(" + EXTRACTOR_TYPE + ")V");
            boolean prepare = !gui && !hud && methodName.equals("prepare") && type.equals("()V");
            boolean mesh = !gui && !hud && methodName.equals("addElementToMesh")
                && type.equals("(Lnet/minecraft/client/renderer/state/gui/GuiElementRenderState;)V");
            if (!setScreen && !extract && !hotbar && !slot && !prepare && !mesh
                    && !decorations && !health && !vehicle) { builder.with(element); return; }
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }

                boolean[] selection = {false};


                boolean[] started = {false};
                mb.transformCode(code, (cb, instruction) -> {
                    if (!started[0]) {
                        started[0] = true;
                        if (decorations) {
                            cb.aload(1).invokestatic(GUI_ANIMATIONS, "liftBegin",
                                MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE + ")V"));
                            sites[0]++;
                        }
                        if (health || vehicle) {
                            Label proceed = cb.newLabel();
                            if (health) cb.aload(1).invokestatic(GUI_STATUS, "health",
                                MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE + ")Z"));
                            else cb.invokestatic(GUI_STATUS, "vehicle", MethodTypeDesc.of(CD_boolean));
                            cb.ifeq(proceed).return_().labelBinding(proceed);
                            sites[0]++;
                        }
                    }
                    if (decorations && instruction instanceof ReturnInstruction) {
                        cb.aload(1).invokestatic(GUI_ANIMATIONS, "liftEnd",
                            MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE + ")V"));
                        cb.with(instruction);
                        returns[0]++;
                        return;
                    }
                    if (setScreen && instruction instanceof FieldInstruction field
                            && field.opcode() == Opcode.PUTFIELD && field.owner().asInternalName().equals(GUI)
                            && field.name().equalsString("screen")) {
                        cb.dup().invokestatic(GUI_ANIMATIONS, "onScreen",
                            MethodTypeDesc.ofDescriptor("(" + SCREEN_DESCRIPTOR + ")V"));
                        cb.with(instruction);
                        sites[0]++;
                        return;
                    }



                    if (extract && instruction instanceof InvokeInstruction call
                            && call.owner().asInternalName().equals(SCREEN)
                            && call.name().equalsString("extractRenderStateWithTooltipAndSubtitles")) {
                        cb.invokestatic(GUI_ANIMATIONS, "screen", MethodTypeDesc.ofDescriptor(
                              "(" + SCREEN_DESCRIPTOR + EXTRACTOR_TYPE + "IIF)V"));
                        sites[0]++;
                        return;
                    }
                    if (prepare && instruction instanceof InvokeInstruction sort
                            && sort.owner().asInternalName().equals(GUI_RENDER_STATE_NAME)
                            && sort.name().equalsString("sortElements")) {
                        cb.aload(0).getfield(ClassDesc.of("net.minecraft.client.gui.render.GuiRenderer"), "renderState",
                                GUI_RENDER_STATE)
                          .invokestatic(GUI_ANIMATIONS, "collect", MethodTypeDesc.of(CD_void, GUI_RENDER_STATE));
                        cb.with(instruction);
                        sites[0]++;
                        return;
                    }
                    if (mesh && instruction instanceof InvokeInstruction build
                            && build.name().equalsString("buildVertices")) {
                        cb.invokestatic(GUI_ANIMATIONS, "build", MethodTypeDesc.ofDescriptor(
                            "(Lnet/minecraft/client/renderer/state/gui/GuiElementRenderState;"
                            + "Lcom/mojang/blaze3d/vertex/VertexConsumer;)V"));
                        sites[0]++;
                        return;
                    }
                    if (hotbar && instruction instanceof FieldInstruction sprite
                            && sprite.opcode() == Opcode.GETSTATIC
                            && sprite.name().equalsString("HOTBAR_SELECTION_SPRITE")) {
                        selection[0] = true;
                    }
                    if (hotbar && selection[0] && instruction instanceof InvokeInstruction blit
                            && blit.name().equalsString("blitSprite") && blit.type().equalsString(BLIT_SPRITE_DESCRIPTOR)) {
                        selection[0] = false;
                        cb.invokestatic(GUI_ANIMATIONS, "selection", MethodTypeDesc.ofDescriptor(
                            "(" + EXTRACTOR_TYPE + BLIT_SPRITE_DESCRIPTOR.substring(1)));
                        sites[0]++;
                        return;
                    }
                    if (slot && instruction instanceof InvokeInstruction item
                            && item.name().equalsString("item") && item.type().equalsString(ITEM_DESCRIPTOR)) {
                        cb.invokestatic(GUI_ANIMATIONS, "item", MethodTypeDesc.ofDescriptor(
                            "(" + EXTRACTOR_TYPE + ITEM_DESCRIPTOR.substring(1)));
                        sites[0]++;
                        return;
                    }
                    cb.with(instruction);
                });
            });
        });

        int expected = name.equals(HUD) ? 5 : 2;
        if (sites[0] != expected || (name.equals(HUD) && returns[0] == 0))
            throw new IllegalStateException("Expected " + expected + " GUI animation hook sites in " + name
                + ", found " + sites[0] + " and " + returns[0] + " lift exits");
        return transformed;
    }

    private static final String BOSS_OVERLAY = "net/minecraft/client/gui/components/BossHealthOverlay";
    private static final ClassDesc HUD_LAYOUT = ClassDesc.of("dev.onyx.bridge.HudLayoutAccess");
    private static final String GRAPHICS_NAME = "net/minecraft/client/gui/GuiGraphicsExtractor";








    private static byte[] hudLayout(ClassFile cf, ClassModel model, String name, byte[] original) {
        try { return hudLayout(cf, model, name); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] HUD layout left " + name + " alone: ", error);
            return original;
        }
    }

    private static byte[] hudLayout(ClassFile cf, ClassModel model, String name) {
        boolean boss = name.equals(BOSS_OVERLAY);
        int kind = boss ? 1 : 0;
        int[] sites = {0}, returns = {0}, entries = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method)) { builder.with(element); return; }
            String methodName = method.methodName().stringValue();
            String type = method.methodType().stringValue();
            boolean target = boss
                ? methodName.equals("extractRenderState") && type.equals("(" + EXTRACTOR_TYPE + ")V")
                : methodName.equals("displayScoreboardSidebar")
                    && type.equals("(" + EXTRACTOR_TYPE + "Lnet/minecraft/world/scores/Objective;)V");
            if (!target) { builder.with(element); return; }
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                boolean[] started = {false};
                mb.transformCode(code, (cb, instruction) -> {
                    if (!started[0]) {
                        started[0] = true;
                        cb.aload(1).ldc(kind).invokestatic(HUD_LAYOUT, "begin",
                            MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE + "I)V"));
                        entries[0]++;
                    }
                    if (instruction instanceof ReturnInstruction) {
                        cb.aload(1).ldc(kind).invokestatic(HUD_LAYOUT, "end",
                            MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE + "I)V"));
                        cb.with(instruction);
                        returns[0]++;
                        return;
                    }
                    if (!boss && instruction instanceof InvokeInstruction fill
                            && fill.owner().asInternalName().equals(GRAPHICS_NAME)
                            && fill.name().equalsString("fill") && fill.type().equalsString("(IIIII)V")) {
                        cb.invokestatic(HUD_LAYOUT, "fill",
                            MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE + "IIIII)V"));
                        sites[0]++;
                        return;
                    }
                    if (boss && instruction instanceof InvokeInstruction text
                            && text.owner().asInternalName().equals(GRAPHICS_NAME) && text.name().equalsString("text")
                            && text.type().equalsString("(Lnet/minecraft/client/gui/Font;Lnet/minecraft/network/chat/Component;III)V")) {
                        cb.invokestatic(HUD_LAYOUT, "bossText", MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE
                            + "Lnet/minecraft/client/gui/Font;Lnet/minecraft/network/chat/Component;III)V"));
                        sites[0]++;
                        return;
                    }
                    cb.with(instruction);
                });
            });
        });

        int expected = boss ? 1 : 2;
        if (entries[0] != 1 || returns[0] == 0 || sites[0] != expected)
            throw new IllegalStateException("Expected " + expected + " HUD layout sites in " + name
                + ", found " + sites[0] + " with " + entries[0] + " entries and " + returns[0] + " exits");
        return transformed;
    }

    private static final ClassDesc DEPOSIT_ACCESS = ClassDesc.of("dev.onyx.bridge.DepositAccess");

    private static final String INVENTORY = "net/minecraft/world/entity/player/Inventory";







    private static byte[] depositSlot(ClassFile cf, ClassModel model, byte[] original) {
        try {
            int[] sites = {0};
            byte[] transformed = cf.transformClass(model, (builder, element) -> {
                if (!(element instanceof MethodModel method) || !method.methodName().equalsString("setSelectedSlot")
                        || !method.methodType().equalsString("(I)V")) { builder.with(element); return; }
                builder.transformMethod(method, (mb, part) -> {
                    if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                    boolean[] started = {false};
                    mb.transformCode(code, (cb, instruction) -> {
                        if (!started[0]) {
                            started[0] = true;
                            Label proceed = cb.newLabel();
                            cb.aload(0).iload(1).invokestatic(DEPOSIT_ACCESS, "dpSlotAllowed",
                                    MethodTypeDesc.of(CD_boolean, CD_Object, CD_int))
                              .ifne(proceed).return_().labelBinding(proceed);
                            sites[0]++;
                        }
                        cb.with(instruction);
                    });
                });
            });
            if (sites[0] != 1) throw new IllegalStateException("No setSelectedSlot in Inventory");
            return transformed;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Deposit slot lock left Inventory alone: ", error);
            return original;
        }
    }

    private static final String PACKET_LISTENER = "net/minecraft/client/multiplayer/ClientPacketListener";








    private static byte[] depositSync(ClassFile cf, ClassModel model, byte[] original) {
        try {
            int[] sites = {0};
            byte[] transformed = cf.transformClass(model, (builder, element) -> {
                if (!(element instanceof MethodModel method)
                        || !(method.methodName().equalsString("handleContainerContent")
                             || method.methodName().equalsString("handleContainerSetSlot"))) { builder.with(element); return; }
                builder.transformMethod(method, (mb, part) -> {
                    if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                    boolean[] done = {false};
                    mb.transformCode(code, (cb, instruction) -> {
                        cb.with(instruction);
                        if (!done[0] && instruction instanceof InvokeInstruction same
                                && same.name().equalsString("ensureRunningOnSameThread")) {
                            done[0] = true;
                            cb.invokestatic(DEPOSIT_ACCESS, "dpSynced", MethodTypeDesc.of(CD_void));
                            sites[0]++;
                        }
                    });
                });
            });
            if (sites[0] != 2) throw new IllegalStateException("Expected two container sync sites, found " + sites[0]);
            return transformed;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Deposit sync left ClientPacketListener alone: ", error);
            return original;
        }
    }

    private static final String SCREEN_CONSTRUCTOR = "net/minecraft/client/gui/screens/MenuScreens$ScreenConstructor";







    private static byte[] depositSilent(ClassFile cf, ClassModel model, byte[] original) {
        try {
            int[] sites = {0};
            byte[] transformed = cf.transformClass(model, (builder, element) -> {
                if (!(element instanceof MethodModel method) || method.code().isEmpty()) { builder.with(element); return; }
                builder.transformMethod(method, (mb, part) -> {
                    if (!(part instanceof CodeModel code)) { mb.with(part); return; }
                    mb.transformCode(code, (cb, instruction) -> {
                        if (instruction instanceof InvokeInstruction show
                                && show.owner().asInternalName().equals(GUI) && show.name().equalsString("setScreen")
                                && show.type().equalsString("(" + SCREEN_DESCRIPTOR + ")V")) {
                            cb.invokestatic(DEPOSIT_ACCESS, "dpShow", MethodTypeDesc.of(CD_void, CD_Object, CD_Object));
                            sites[0]++;
                            return;
                        }
                        cb.with(instruction);
                    });
                });
            });
            if (sites[0] == 0) throw new IllegalStateException("No menu screen shown in " + model.thisClass().asInternalName());
            return transformed;
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Silent deposit left the menu screens alone: ", error);
            return original;
        }
    }

    private static final ClassDesc GLOW_ACCESS = ClassDesc.of("dev.onyx.bridge.GlowAccess");
    private static final ClassDesc BACKGROUND_ACCESS = ClassDesc.of("dev.onyx.bridge.BackgroundAccess");
    private static final String SCREEN = "net/minecraft/client/gui/screens/Screen";
    private static final ClassDesc EXTRACTOR = ClassDesc.of("net.minecraft.client.gui.GuiGraphicsExtractor");
    private static final ClassDesc SCREEN_TYPE = ClassDesc.of("net.minecraft.client.gui.screens.Screen");







    private static final String[] SCREEN_METHODS = {
        "extractPanorama", "(Lnet/minecraft/client/gui/GuiGraphicsExtractor;F)V",
        "extractBlurredBackground", "(Lnet/minecraft/client/gui/GuiGraphicsExtractor;)V",
        "extractMenuBackground", "(Lnet/minecraft/client/gui/GuiGraphicsExtractor;)V"};
    public static final int SCREEN_BACKGROUND_SITES = SCREEN_METHODS.length / 2;

    private static final int SCREEN_FILL = SCREEN_BACKGROUND_SITES - 1;


    private static int screenMethod(MethodModel method) {
        for (int i = 0; i < SCREEN_METHODS.length; i += 2)
            if (method.methodName().equalsString(SCREEN_METHODS[i])
                && method.methodType().equalsString(SCREEN_METHODS[i + 1])) return i / 2;
        return -1;
    }







    private static final String ENTITY_DISPATCHER = "net/minecraft/client/renderer/entity/EntityRenderDispatcher";
    private static final String EXTRACT_ENTITY_DESCRIPTOR =
        "(Lnet/minecraft/world/entity/Entity;F)Lnet/minecraft/client/renderer/entity/state/EntityRenderState;";
    private static final ClassDesc ENTITY = ClassDesc.of("net.minecraft.world.entity.Entity");
    private static final ClassDesc ENTITY_RENDER_STATE =
        ClassDesc.of("net.minecraft.client.renderer.entity.state.EntityRenderState");
    private static final String LEVEL_RENDER_DESCRIPTOR =
        "(Lcom/mojang/blaze3d/resource/GraphicsResourceAllocator;Lnet/minecraft/client/DeltaTracker;Z"
        + "Lnet/minecraft/client/renderer/state/level/CameraRenderState;Lorg/joml/Matrix4fc;"
        + "Lcom/mojang/blaze3d/buffers/GpuBufferSlice;Lorg/joml/Vector4f;Z)V";
    private static final String POST_CHAIN_NAME = "net/minecraft/client/renderer/PostChain";
    private static final ClassDesc POST_CHAIN = ClassDesc.of("net.minecraft.client.renderer.PostChain");
    private static final ClassDesc FRAME_GRAPH_BUILDER =
        ClassDesc.of("com.mojang.blaze3d.framegraph.FrameGraphBuilder");
    private static final ClassDesc POST_TARGET_BUNDLE =
        ClassDesc.of("net.minecraft.client.renderer.PostChain$TargetBundle");
    private static final ClassDesc GPU_TEXTURE_VIEW = ClassDesc.of("com.mojang.blaze3d.textures.GpuTextureView");
    private static final ClassDesc ZOOM_ACCESS = ClassDesc.of("dev.onyx.bridge.ZoomAccess");
    private static final ClassDesc AMBIENCE_ACCESS = ClassDesc.of("dev.onyx.bridge.AmbienceAccess");

    private static final String LIGHTMAP = "net/minecraft/client/renderer/Lightmap";
    private static final String CLIENT_CLOCK = "net/minecraft/client/ClientClockManager";
    private static final ClassDesc LIGHTMAP_STATE =
        ClassDesc.of("net.minecraft.client.renderer.state.LightmapRenderState");
    private static final String LIGHTMAP_DESCRIPTOR =
        "(Lnet/minecraft/client/renderer/state/LightmapRenderState;)V";
    private static final String CLOCK_DESCRIPTOR = "(Lnet/minecraft/core/Holder;)J";





    private static final String LEVEL = "net/minecraft/world/level/Level";
    private static final String CLIENT_LEVEL = "net/minecraft/client/multiplayer/ClientLevel";
    private static final ClassDesc LEVEL_TYPE = ClassDesc.of("net.minecraft.world.level.Level");

    private static final String BIOME_COLORS = "net/minecraft/client/renderer/BiomeColors";
    private static final String BIOME_COLOR_DESCRIPTOR =
        "(Lnet/minecraft/client/renderer/block/BlockAndTintGetter;Lnet/minecraft/core/BlockPos;"
        + "Lnet/minecraft/world/level/ColorResolver;)I";
    private static final ClassDesc COLOR_RESOLVER = ClassDesc.of("net.minecraft.world.level.ColorResolver");





    private static final String TINT_SOURCE = "net/minecraft/client/color/block/BlockTintSource";
    private static final String TINT_SOURCE_DESCRIPTOR =
        "(Lnet/minecraft/world/level/block/state/BlockState;"
        + "Lnet/minecraft/client/renderer/block/BlockAndTintGetter;Lnet/minecraft/core/BlockPos;)I";
    private static final ClassDesc BLOCK_STATE = ClassDesc.of("net.minecraft.world.level.block.state.BlockState");
    private static final ClassDesc BLOCK_POS = ClassDesc.of("net.minecraft.core.BlockPos");





    private static final String RENDER_SECTION =
        "net/minecraft/client/renderer/chunk/SectionRenderDispatcher$RenderSection";

    private static final String FOV_MODIFIER = "modifyFovBasedOnDeathOrFluid";

    private static final String HAND_METHOD = "renderItemInHand";
    private static final String HAND_DESCRIPTOR =
        "(Lnet/minecraft/client/renderer/state/level/CameraRenderState;FLorg/joml/Matrix4fc;)V";
    private static native void render(Object surface, Object encoder, Object view);
    private static native void release(Object encoder);
    private static native boolean chat(String message);
    private static native boolean key(Object client, long window, int action, Object event);
    private static native boolean fog(float[] values);
    private static native void worldRendered(Object target, float m22, float m32, double[] weather);
    private static native boolean zoom(float[] values);
    private static native boolean zoomHand();
    private static native boolean camera(double[] values);
    private static native boolean skybox(Object target, float[] inverse);
    private static native boolean skyHidden();
    private static native boolean clouds();
    private static native boolean ambience(float[] values);
    private static native long ambienceTime(long stock);
    private static native int ambienceFrame();
    private static native int ambienceTint(int stock, int kind, int x, int y, int z);
    private static native int glowOutline(int flags, int stock);
    private static native boolean glowFriend(String name);
    private static native boolean glowComposite(Object outline, Object color);
    private static native boolean handOutline(Object mask, Object color, Object depth, float strength, float[] boxes);






    public static int onGlowOutline(int flags, int stock) {
        if (!enabled) return stock;
        try { return glowOutline(flags, stock); }
        catch (Throwable error) { return stock; }
    }






    public static boolean onGlowFriend(String name) {
        if (!enabled) return false;
        try { return glowFriend(name); }
        catch (Throwable error) { return false; }
    }












    public static boolean onHandOutline(Object mask, Object color, Object depth, float strength, float[] boxes) {
        if (!enabled) return false;
        try { return handOutline(mask, color, depth, strength, boxes); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Hand outline failed: ", error);
            return false;
        }
    }

    public static boolean onGlowComposite(Object outline, Object color) {
        if (!enabled) return false;
        try { return glowComposite(outline, color); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Glow composite failed: ", error);
            return false;
        }
    }






    public static int onAmbienceFrame() {
        if (!enabled) return 0;
        try { return ambienceFrame(); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Ambience frame failed: ", error);
            return 0;
        }
    }






    public static int onAmbienceTint(int stock, int kind, int x, int y, int z) {
        if (!enabled) return stock;
        try { return ambienceTint(stock, kind, x, y, z); }
        catch (Throwable error) { return stock; }
    }





    public static boolean onAmbience(float[] values) {
        if (!enabled || values == null || values.length != 9) return false;
        try { return ambience(values); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Ambience override failed: ", error);
            return false;
        }
    }


    public static long onAmbienceTime(long stock) {
        if (!enabled) return stock;
        try { return ambienceTime(stock); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Ambience clock failed: ", error);
            return stock;
        }
    }





    public static boolean onFog(float[] values) {
        if (!enabled || values == null || values.length != 10) return false;
        try { return fog(values); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Fog override failed: ", error);
            return false;
        }
    }





    public static boolean onSkybox(Object target, float[] inverse) {
        if (!enabled || target == null || inverse == null || inverse.length != 16) return false;
        try { return skybox(target, inverse); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Skybox pass failed: ", error);
            return false;
        }
    }


    public static boolean onSkyHidden() {
        if (!enabled) return false;
        try { return skyHidden(); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Skybox state unavailable: ", error);
            return false;
        }
    }


    public static boolean onCloudsHidden() {
        if (!enabled) return false;
        try { return clouds(); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Cloud state unavailable: ", error);
            return false;
        }
    }






    public static boolean onZoom(float[] values) {
        if (!enabled || values == null || values.length != 3) return false;
        try { return zoom(values); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Zoom override failed: ", error);
            return false;
        }
    }






    public static boolean onZoomHand() {
        if (!enabled) return false;
        try { return zoomHand(); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Zoom viewmodel check failed: ", error);
            return false;
        }
    }





    public static boolean onCamera(double[] values) {
        if (!enabled || values == null || values.length != 9) return false;
        try { return camera(values); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Free camera failed: ", error);
            return false;
        }
    }






    public static void onWorldRendered(Object target, float m22, float m32, double[] weather) {
        if (!enabled) return;
        try { worldRendered(target, m22, m32, weather); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Fog blur pass failed: ", error);
        }
    }
    private static native void world();

    public static boolean onKey(Object client, long window, int action, Object event) {
        if (!enabled) return false;
        try { return key(client, window, action, event); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Module keyboard callback failed: ", error);
            return false;
        }
    }






    public static boolean onyxCommand(String line) {
        if (!enabled || line == null) return false;
        String text = line.stripLeading();
        return text.length() > 1 && text.charAt(0) == '.' && Character.isLetter(text.charAt(1));
    }


    public static boolean onChat(String message) {
        if (!enabled || message == null) return false;
        try { return chat(message); }
        catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Chat command failed: ", error);
            return false;
        }
    }

    public static void beforeBlit(Object surface, Object encoder, Object view) {

        try { render(surface, encoder, view); }
        catch (Throwable error) {
            enabled = false;
            NativeBridge.warnOnce("[onyx] Render bridge disabled: ", error);
        }
    }



    public static void beforeGui() {
        if (!enabled) return;
        try { world(); }
        catch (Throwable error) { NativeBridge.warnOnce("[onyx] World layer failed: ", error); }
    }
    public static void afterWaitIdle(Object encoder) {
        try { release(encoder); }
        catch (Throwable error) { NativeBridge.warnOnce("[onyx] Renderer cleanup failed: ", error); }
    }

    private static final ClassDesc NO_RENDER=ClassDesc.of("dev.onyx.bridge.NoRenderAccess");
    private static native int noRender(boolean burning,int hurt,int player);
    public static int onNoRender(boolean burning,int hurt,int player) {
        if(!enabled)return 0;
        try {return noRender(burning,hurt,player);}catch(Throwable ignored){return 0;}
    }
    private static byte[] noRenderTransform(ClassFile cf,ClassModel model,String owner) {
        boolean visuals=owner.equals("net/minecraft/client/Camera") || owner.equals("net/minecraft/client/renderer/GameRenderer")
            || owner.equals("net/minecraft/client/gui/Hud") || owner.equals("net/minecraft/client/renderer/Lightmap")
            || owner.equals("net/minecraft/client/renderer/fog/environment/MobEffectFogEnvironment")
            || owner.equals("net/minecraft/client/renderer/entity/LivingEntityRenderer")
            || owner.equals("net/minecraft/client/renderer/ItemInHandRenderer");
        return cf.transformClass(model,(builder,element)-> {
            if(!(element instanceof MethodModel method)){builder.with(element);return;}
            String name=method.methodName().stringValue();
            int suppress=0;
            if(owner.equals("net/minecraft/client/renderer/GameRenderer")) {
                if(name.equals("bobHurt"))suppress=1;
                if(name.equals("bobView"))suppress=32768;
            }
            if(owner.equals("net/minecraft/client/multiplayer/ClientPacketListener") && name.equals("handleParticleEvent"))suppress=8;
            if(owner.equals("net/minecraft/client/renderer/ScreenEffectRenderer")) {
                if(name.equals("submitWater"))suppress=2048;
                if(name.equals("submitBlockSprite"))suppress=4096;
                if(name.equals("renderItemActivationAnimation"))suppress=65536;
            }
            if(owner.equals("net/minecraft/client/gui/Hud")) {
                if(name.equals("extractVignette"))suppress=16384;
                if(name.equals("extractPortalOverlay"))suppress=512;
                if(name.equals("extractConfusionOverlay"))suppress=256;
            }
            final int bit=suppress;
            builder.transformMethod(method,(mb,part)-> {
                if(!(part instanceof CodeModel code)){mb.with(part);return;}
                mb.withCode(cb-> {
                    if(owner.equals("net/minecraft/client/particle/ParticleEngine") && name.equals("add"))
                        cb.aload(1).invokestatic(NO_RENDER,"particle",MethodTypeDesc.of(CD_void,CD_Object));
                    if(owner.equals("net/minecraft/client/renderer/ScreenEffectRenderer") && name.equals("buildFireQuad"))
                        cb.aload(2).invokestatic(NO_RENDER,"lowerFire",MethodTypeDesc.of(CD_Object,CD_Object))
                            .checkcast(ClassDesc.of("org.joml.Matrix4f")).astore(2);
                    if(bit!=0)cb.loadConstant(bit).invokestatic(NO_RENDER,"hide",MethodTypeDesc.of(CD_boolean,CD_int)).ifThen(b->b.return_());
                    if(owner.equals("net/minecraft/client/renderer/ScreenEffectRenderer") && name.equals("submitFire"))
                        cb.aload(0).invokestatic(NO_RENDER,"fire",MethodTypeDesc.of(CD_boolean,CD_Object)).ifThen(b->b.return_());
                    if(owner.equals("net/minecraft/client/gui/Hud") && name.equals("extractTextureOverlay"))
                        cb.aload(2).invokestatic(NO_RENDER,"texture",MethodTypeDesc.of(CD_boolean,CD_Object)).ifThen(b->b.return_());
                    if(owner.equals("net/minecraft/client/Camera") && name.equals("modifyFovBasedOnDeathOrFluid"))

                        cb.loadConstant(2).invokestatic(NO_RENDER,"hide",MethodTypeDesc.of(CD_boolean,CD_int)).ifThen(b->b.fload(2).freturn());
                    cb.transform(code,(CodeTransform) (body,instruction)-> {
                        if(visuals && instruction instanceof InvokeInstruction i) {
                            if(i.name().equalsString("hasEffect") && i.type().equalsString("(Lnet/minecraft/core/Holder;)Z")) {
                                body.invokestatic(NO_RENDER,"effect",MethodTypeDesc.ofDescriptor("(Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/core/Holder;)Z"));return;
                            }
                            if(i.name().equalsString("getEffectBlendFactor") && i.type().equalsString("(Lnet/minecraft/core/Holder;F)F")) {
                                body.invokestatic(NO_RENDER,"blend",MethodTypeDesc.ofDescriptor("(Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/core/Holder;F)F"));return;
                            }
                            if((owner.endsWith("LivingEntityRenderer") || owner.endsWith("ItemInHandRenderer")) && (i.name().equalsString("isInvisible") || i.name().equalsString("isInvisibleTo"))) {
                                body.with(instruction).invokestatic(NO_RENDER,"invisible",MethodTypeDesc.of(CD_boolean,CD_boolean));return;
                            }
                        }
                        body.with(instruction);
                        if(owner.endsWith("LivingEntityRenderer") && instruction instanceof FieldInstruction f
                            && f.opcode()==Opcode.GETFIELD && f.type().equalsString("Z")
                            && (f.name().equalsString("isInvisible") || f.name().equalsString("isInvisibleToPlayer")))
                            body.invokestatic(NO_RENDER,"invisible",MethodTypeDesc.of(CD_boolean,CD_boolean));
                        if(owner.startsWith("net/minecraft/client/particle/") && name.equals("extractRenderState")
                            && instruction instanceof FieldInstruction f && f.opcode()==Opcode.GETFIELD
                            && f.name().equalsString("particles") && f.type().equalsString("Ljava/util/Queue;"))
                            body.invokestatic(NO_RENDER,"particles",MethodTypeDesc.ofDescriptor("(Ljava/util/Queue;)Ljava/util/Queue;"));
                        if(visuals && instruction instanceof FieldInstruction field && field.opcode()==Opcode.GETFIELD && field.type().equalsString("F")) {
                            String f=field.name().stringValue();int flag=0;float replacement=0;
                            if(f.equals("fovModifier") || f.equals("oldFovModifier")){flag=2;replacement=1;}
                            if(f.equals("portalEffectIntensity") || f.equals("oPortalEffectIntensity"))flag=512;
                            if(f.equals("darknessEffectScale"))flag=128;
                            if(flag!=0)body.loadConstant(flag).loadConstant(replacement).invokestatic(NO_RENDER,"value",MethodTypeDesc.of(CD_float,CD_float,CD_int,CD_float));
                        }
                    });
                });
            });
        });
    }
    public static byte[] transform(byte[] original) {
        ClassFile cf = ClassFile.of(ClassFile.ClassHierarchyResolverOption.of(
            ClassHierarchyResolver.ofResourceParsing(NativeBridge.class.getClassLoader())));
        ClassModel model = cf.parse(original);
        String name = model.thisClass().asInternalName();
        original=noRenderTransform(cf,model,name);
        model=cf.parse(original);
        if(name.equals("net/minecraft/client/renderer/ScreenEffectRenderer") || name.equals("net/minecraft/client/particle/ParticleEngine")
            || name.equals("net/minecraft/client/renderer/fog/environment/MobEffectFogEnvironment")
            || name.equals("net/minecraft/client/particle/QuadParticleGroup")
            || name.equals("net/minecraft/client/particle/ItemPickupParticleGroup")
            || name.equals("net/minecraft/client/particle/ElderGuardianParticleGroup"))return original;

        if (name.equals(PACK)) return packOpen(cf, model);
        if (name.equals(COMMAND_SUGGESTIONS)) return commandSuggestions(cf, model);
        if (name.equals(FEATURE_DISPATCHER)) return featureDispatcher(cf, model);
        if (name.equals(LEVEL_RENDERER)) model = cf.parse(outlineTarget(cf, model));
        if (name.equals(CONTAINER_SCREEN) || name.equals(CHEST_SCREEN))
            return containerScreen(cf, model, name.equals(CHEST_SCREEN));
        if (name.equals(BOSS_OVERLAY)) return hudLayout(cf, model, name, original);
        if (name.equals(SCREEN_CONSTRUCTOR)) return depositSilent(cf, model, original);
        if (name.equals(HUD)) {
            original = hudLayout(cf, model, name, original);
            model = cf.parse(original);
        }
        if (name.equals(GUI) || name.equals(HUD) || name.equals(GUI_RENDERER)) return guiAnimations(cf, model, name, original);
        boolean surface = name.equals("com/mojang/blaze3d/vulkan/VulkanGpuSurface");
        boolean encoder = name.equals("com/mojang/blaze3d/vulkan/VulkanCommandEncoder");
        boolean chat = name.equals("net/minecraft/client/gui/screens/ChatScreen");
        boolean pause = name.equals("net/minecraft/client/gui/screens/PauseScreen");



        boolean screen = name.equals(SCREEN);
        boolean keyboard = name.equals("net/minecraft/client/KeyboardHandler");
        boolean fog = name.equals(FOG_RENDERER);
        boolean world = name.equals("net/minecraft/client/renderer/GameRenderer");
        boolean zoom = name.equals(CAMERA);
        boolean mouse = name.equals(MOUSE_HANDLER);
        boolean sky = name.equals(SKY_RENDERER);
        boolean cloud = name.equals(CLOUD_RENDERER);
        boolean lightmap = name.equals(LIGHTMAP);
        boolean clock = name.equals(CLIENT_CLOCK);
        boolean tint = name.equals(BIOME_COLORS);
        boolean fixedTint = name.equals(TINT_SOURCE);
        boolean chunkFade = name.equals(RENDER_SECTION);
        boolean rain = name.equals(LEVEL);
        boolean flash = name.equals(CLIENT_LEVEL);



        boolean glowColor = name.equals(ENTITY_DISPATCHER);
        boolean glowDraw = name.equals(LEVEL_RENDERER);

        if (!surface && !encoder && !chat && !pause && !keyboard && !fog && !world && !zoom && !mouse
                && !sky && !cloud && !lightmap && !clock && !tint && !fixedTint && !chunkFade
                && !glowColor && !glowDraw && !screen && !rain && !flash)
            return AuraTransform.transform(name.equals(INVENTORY) ? depositSlot(cf, model, original)
                : name.equals(PACKET_LISTENER) ? depositSync(cf, model, original) : original);



        String methodName = surface ? "blitFromTexture" : chat ? "handleChatInput"
            : keyboard ? "keyPress" : pause ? "createPauseMenu"
            : fog ? "setupFog" : world ? "render" : zoom ? "calculateFov" : mouse ? "turnPlayer"
            : cloud ? "render" : lightmap ? "render" : clock ? "getTotalTicks"
            : tint ? "getAverageColor" : fixedTint ? "colorInWorld"
            : chunkFade ? "setFadeDuration"
            : rain ? "getRainLevel" : flash ? "setSkyFlashTime"
            : glowColor ? "extractEntity"
            : glowDraw ? "doEntityOutline" : sky || screen ? "" : "destroy";
        String descriptor = surface
            ? "(Lcom/mojang/blaze3d/systems/CommandEncoderBackend;Lcom/mojang/blaze3d/textures/GpuTextureView;)V"
            : chat ? "(Ljava/lang/String;Z)V"
            : keyboard ? "(JILnet/minecraft/client/input/KeyEvent;)V"
            : fog ? "(Lnet/minecraft/client/Camera;ILnet/minecraft/client/DeltaTracker;FLnet/minecraft/client/multiplayer/ClientLevel;)Lnet/minecraft/client/renderer/fog/FogData;"
            : world ? "(Lnet/minecraft/client/DeltaTracker;Z)V" : zoom ? "(F)F" : mouse ? "(D)V"
            : cloud ? CLOUD_DESCRIPTOR : lightmap ? LIGHTMAP_DESCRIPTOR
            : clock ? CLOCK_DESCRIPTOR : tint ? BIOME_COLOR_DESCRIPTOR
            : fixedTint ? TINT_SOURCE_DESCRIPTOR : chunkFade ? "(J)V"
            : rain ? "(F)F" : flash ? "(I)V"
            : glowColor ? EXTRACT_ENTITY_DESCRIPTOR
            : glowDraw ? "()V"
            : sky || screen ? "" : "()V";











        int expected = pause ? PAUSE_ICON_BUTTONS : world ? 3 : sky ? SKY_DRAWS
            : screen ? SCREEN_BACKGROUND_SITES + DIM_SITES : glowDraw ? 2 : zoom ? 8 : chat ? 2 : 1;
        int[] matches = {0};


        int[] outlineChain = {0};
        byte[] transformed = cf.transformClass(model, (builder, element) -> {
            boolean handMethod = world && element instanceof MethodModel candidate
                && candidate.methodName().equalsString(HAND_METHOD)
                && candidate.methodType().equalsString(HAND_DESCRIPTOR);

            boolean chatScroll = chat && element instanceof MethodModel candidate
                && candidate.methodName().equalsString("mouseScrolled")
                && candidate.methodType().equalsString("(DDDD)Z");
            boolean alignMethod = zoom && element instanceof MethodModel candidate
                && candidate.methodName().equalsString(ALIGN_METHOD)
                && candidate.methodType().equalsString("(F)V");
            boolean levelMethod = world && element instanceof MethodModel candidate
                && candidate.methodName().equalsString("renderLevel")
                && candidate.methodType().equalsString("(Lnet/minecraft/client/DeltaTracker;)V");


            boolean chainMethod = glowDraw && element instanceof MethodModel candidate
                && candidate.methodName().equalsString("render")
                && candidate.methodType().equalsString(LEVEL_RENDER_DESCRIPTOR);
            int skyIndex = sky && element instanceof MethodModel candidate
                ? skyMethod(candidate) : -1;
            int screenIndex = screen && element instanceof MethodModel candidate
                ? screenMethod(candidate) : -1;


            boolean dimMethod = screen && element instanceof MethodModel candidate
                && ((candidate.methodName().equalsString("extractTransparentBackground")
                        && candidate.methodType().equalsString("(" + EXTRACTOR_TYPE + ")V"))
                    || (candidate.methodName().equalsString("extractMenuBackgroundTexture")
                        && candidate.methodType().equalsString(MENU_TEXTURE_DESCRIPTOR)));
            if (element instanceof MethodModel method && (handMethod || levelMethod || chainMethod || alignMethod
                    || chatScroll
                    || skyIndex >= 0
                    || screenIndex >= 0 || dimMethod
                    || (method.methodName().equalsString(methodName)
                        && method.methodType().equalsString(descriptor)))) {
                builder.transformMethod(method, (mb, part) -> {
                    if (part instanceof CodeModel code) {
                        mb.withCode(cb -> {
                            if (surface) {
                                cb.aload(0).aload(1).aload(2).invokestatic(SELF, "beforeBlit",
                                    MethodTypeDesc.of(CD_void, CD_Object, CD_Object, CD_Object));
                                matches[0]++;
                            }
                            if (keyboard) {
                                Label proceed = cb.newLabel();
                                cb.aload(0).getfield(ClassDesc.of("net.minecraft.client.KeyboardHandler"), "minecraft",
                                        ClassDesc.of("net.minecraft.client.Minecraft"))
                                  .lload(1).iload(3).aload(4).invokestatic(SELF, "onKey",
                                        MethodTypeDesc.of(CD_boolean, CD_Object, CD_long, CD_int, CD_Object))
                                  .ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (screenIndex >= 0) {







                                Label proceed = cb.newLabel();
                                if (screenIndex == SCREEN_FILL)
                                    cb.aload(0).aload(1).invokestatic(BACKGROUND_ACCESS, "draw",
                                        MethodTypeDesc.of(CD_boolean, SCREEN_TYPE, EXTRACTOR));
                                else
                                    cb.aload(0).invokestatic(BACKGROUND_ACCESS, "hide",
                                        MethodTypeDesc.of(CD_boolean, SCREEN_TYPE));
                                cb.ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (skyIndex >= 0) {











                                Label proceed = cb.newLabel();
                                cb.invokestatic(SKYBOX_ACCESS,
                                    skyIndex < SKY_LEADERS ? "drawSky" : "hideSky",
                                    MethodTypeDesc.of(CD_boolean))
                                  .ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (cloud) {
                                Label proceed = cb.newLabel();
                                cb.invokestatic(SKYBOX_ACCESS, "hideClouds", MethodTypeDesc.of(CD_boolean))
                                  .ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (handMethod) {








                                Label proceed = cb.newLabel();
                                cb.invokestatic(ZOOM_ACCESS, "hideHand", MethodTypeDesc.of(CD_boolean))
                                  .ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (alignMethod) {



                                cb.aload(0).fload(1).invokestatic(CAMERA_ACCESS, "begin",
                                    MethodTypeDesc.of(CD_void, CD_Object, CD_float));
                                matches[0]++;
                            }
                            if (lightmap) {




                                cb.aload(1).invokestatic(AMBIENCE_ACCESS, "apply",
                                    MethodTypeDesc.of(CD_void, LIGHTMAP_STATE));
                                matches[0]++;
                            }
                            if (flash) {



                                Label proceed = cb.newLabel();
                                cb.invokestatic(AMBIENCE_ACCESS, "keepSky", MethodTypeDesc.of(CD_boolean))
                                  .ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (chunkFade) {





                                cb.lconst_0().lstore(1);
                                matches[0]++;
                            }
                            if (chatScroll) {


                                Label proceed = cb.newLabel();
                                cb.dload(7).invokestatic(HAND_ACCESS, "scroll", MethodTypeDesc.of(CD_boolean, CD_double))
                                  .ifeq(proceed).iconst_1().ireturn().labelBinding(proceed);
                                matches[0]++;
                            }
                            if (chat && !chatScroll) {


                                Label proceed = cb.newLabel();
                                cb.aload(1).invokestatic(SELF, "onChat", MethodTypeDesc.of(CD_boolean, CD_String))
                                  .ifeq(proceed).return_().labelBinding(proceed);
                                matches[0]++;
                            }
                            cb.transform(code, (CodeTransform) (body, instruction) -> {
                                if (alignMethod) {





                                    if (instruction instanceof InvokeInstruction view
                                            && view.owner().asInternalName().equals(ENTITY_NAME)
                                            && view.type().equalsString("(F)F")
                                            && (view.name().equalsString("getViewYRot")
                                                || view.name().equalsString("getViewXRot"))) {
                                        body.with(instruction);
                                        body.invokestatic(CAMERA_ACCESS,
                                            view.name().equalsString("getViewYRot") ? "yaw" : "pitch",
                                            MethodTypeDesc.of(CD_float, CD_float));
                                        matches[0]++;
                                        return;
                                    }
                                    if (instruction instanceof FieldInstruction field
                                            && field.opcode() == Opcode.PUTFIELD
                                            && field.owner().asInternalName().equals(CAMERA)
                                            && field.name().equalsString("detached")) {
                                        body.invokestatic(CAMERA_ACCESS, "detached",
                                            MethodTypeDesc.of(CD_boolean, CD_boolean));
                                        body.with(instruction);
                                        matches[0]++;
                                        return;
                                    }


                                    if (instruction instanceof ReturnInstruction) {
                                        body.aload(0).invokestatic(CAMERA_ACCESS, "place",
                                            MethodTypeDesc.of(CD_void, CD_Object));
                                        body.with(instruction);
                                        matches[0]++;
                                        return;
                                    }
                                }



                                if (mouse && instruction instanceof InvokeInstruction turn
                                        && turn.owner().asInternalName().equals("net/minecraft/client/player/LocalPlayer")
                                        && turn.name().equalsString("turn") && turn.type().equalsString("(DD)V")) {
                                    body.invokestatic(CAMERA_ACCESS, "turn",
                                        MethodTypeDesc.of(CD_void, CD_Object, CD_double, CD_double));
                                    matches[0]++;
                                    return;
                                }




                                if (fog && instruction instanceof ReturnInstruction end
                                        && end.opcode() == Opcode.ARETURN) {
                                    body.dup().invokestatic(FOG_ACCESS, "apply",
                                        MethodTypeDesc.of(CD_void, FOG_DATA));
                                    body.with(instruction);
                                    matches[0]++;
                                    return;
                                }





                                if (clock && instruction instanceof ReturnInstruction end
                                        && end.opcode() == Opcode.LRETURN) {
                                    body.invokestatic(AMBIENCE_ACCESS, "clockTime",
                                        MethodTypeDesc.of(CD_long, CD_long));
                                    body.with(instruction);
                                    matches[0]++;
                                    return;
                                }





                                if (tint && instruction instanceof ReturnInstruction end
                                        && end.opcode() == Opcode.IRETURN) {
                                    body.aload(2).aload(1).invokestatic(AMBIENCE_ACCESS, "tint",
                                        MethodTypeDesc.of(CD_int, CD_int, COLOR_RESOLVER, BLOCK_POS));
                                    body.with(instruction);
                                    matches[0]++;
                                    return;
                                }





                                if (fixedTint && instruction instanceof ReturnInstruction end
                                        && end.opcode() == Opcode.IRETURN) {
                                    body.aload(1).aload(3).invokestatic(AMBIENCE_ACCESS, "leafTint",
                                        MethodTypeDesc.of(CD_int, CD_int, BLOCK_STATE, BLOCK_POS));
                                    body.with(instruction);
                                    matches[0]++;
                                    return;
                                }



                                if (rain && instruction instanceof ReturnInstruction end
                                        && end.opcode() == Opcode.FRETURN) {
                                    body.aload(0).invokestatic(AMBIENCE_ACCESS, "rain",
                                        MethodTypeDesc.of(CD_float, CD_float, LEVEL_TYPE));
                                    body.with(instruction);
                                    matches[0]++;
                                    return;
                                }
                                if (dimMethod && instruction instanceof InvokeInstruction fill
                                        && fill.owner().asInternalName().equals("net/minecraft/client/gui/GuiGraphicsExtractor")
                                        && ((fill.name().equalsString("fillGradient") && fill.type().equalsString("(IIIIII)V"))
                                            || (fill.name().equalsString("blit") && fill.type().equalsString(MENU_BLIT_DESCRIPTOR)))) {
                                    boolean gradient = fill.name().equalsString("fillGradient");
                                    body.invokestatic(GUI_ANIMATIONS, gradient ? "dimGradient" : "dimTexture",
                                        MethodTypeDesc.ofDescriptor("(" + EXTRACTOR_TYPE
                                            + (gradient ? "IIIIII)V" : MENU_BLIT_DESCRIPTOR.substring(1))));
                                    matches[0]++;
                                    return;
                                }
                                if (pause && instruction instanceof InvokeInstruction add
                                        && add.owner().asInternalName().equals(LINEAR_LAYOUT)
                                        && add.name().equalsString("addChild")
                                        && add.type().equalsString(ADD_CHILD)) {





                                    body.pop2().aconst_null();
                                    matches[0]++;
                                    return;
                                }






                                if (glowColor && instruction instanceof ReturnInstruction state
                                        && state.opcode() == Opcode.ARETURN) {
                                    body.dup().aload(1).invokestatic(GLOW_ACCESS, "outline",
                                        MethodTypeDesc.of(CD_void, ENTITY_RENDER_STATE, ENTITY));
                                    body.with(instruction);
                                    matches[0]++;
                                    return;
                                }






                                if (glowDraw && instruction instanceof InvokeInstruction blit
                                        && blit.owner().asInternalName().equals(RENDER_TARGET_NAME)
                                        && blit.name().equalsString("blitAndBlendToTexture")) {
                                    body.invokestatic(GLOW_ACCESS, "composite", MethodTypeDesc.of(
                                        CD_void, RENDER_TARGET, GPU_TEXTURE_VIEW, GPU_TEXTURE_VIEW));
                                    matches[0]++;
                                    return;
                                }











                                if (chainMethod && outlineChain[0] == 0
                                        && instruction instanceof InvokeInstruction chain
                                        && chain.owner().asInternalName().equals(POST_CHAIN_NAME)
                                        && chain.name().equalsString("addToFrame")) {
                                    body.invokestatic(GLOW_ACCESS, "outlinePost", MethodTypeDesc.of(
                                        CD_void, POST_CHAIN, FRAME_GRAPH_BUILDER, CD_int, CD_int,
                                        POST_TARGET_BUNDLE));
                                    outlineChain[0]++;
                                    matches[0]++;
                                    return;
                                }


                                if (world && instruction instanceof InvokeInstruction gui
                                        && gui.owner().asInternalName().equals(GUI_RENDERER)
                                        && gui.name().equalsString("render") && gui.type().equalsString("()V")) {
                                    body.invokestatic(SELF, "beforeGui", MethodTypeDesc.of(CD_void));
                                    matches[0]++;
                                }
                                body.with(instruction);






                                if (world && instruction instanceof InvokeInstruction done
                                        && done.owner().asInternalName().equals(LEVEL_RENDERER)
                                        && done.name().equalsString("render")) {
                                    body.aload(0).getfield(GAME_RENDERER, "mainRenderTarget", RENDER_TARGET)
                                        .aload(0).getfield(GAME_RENDERER, "gameRenderState", GAME_RENDER_STATE)
                                        .getfield(GAME_RENDER_STATE, "levelRenderState", LEVEL_RENDER_STATE)
                                        .getfield(LEVEL_RENDER_STATE, "cameraRenderState", CAMERA_RENDER_STATE)
                                        .getfield(CAMERA_RENDER_STATE, "projectionMatrix", MATRIX4F)
                                        .invokestatic(FOG_ACCESS, "worldRendered",
                                            MethodTypeDesc.of(CD_void, RENDER_TARGET, MATRIX4F));
                                    matches[0]++;
                                }





                                if (zoom && instruction instanceof InvokeInstruction fovModifier
                                        && fovModifier.owner().asInternalName().equals(CAMERA)
                                        && fovModifier.name().equalsString(FOV_MODIFIER)
                                        && fovModifier.type().equalsString("(FF)F")) {
                                    body.invokestatic(ZOOM_ACCESS, "fov", MethodTypeDesc.of(CD_float, CD_float));
                                    matches[0]++;
                                }
                                if (encoder && instruction instanceof InvokeInstruction invoke
                                        && invoke.owner().asInternalName().equals("com/mojang/blaze3d/vulkan/VulkanQueue")
                                        && invoke.name().equalsString("waitIdle") && invoke.type().equalsString("()V")) {
                                    body.aload(0).invokestatic(SELF, "afterWaitIdle", MethodTypeDesc.of(CD_void, CD_Object));
                                    matches[0]++;
                                }
                            });
                        });
                    } else mb.with(part);
                });
            } else builder.with(element);
        });
        if (matches[0] != expected)
            throw new IllegalStateException("Expected " + expected + " hook sites in " + name + ", found " + matches[0]);
        return transformed;
    }
}
