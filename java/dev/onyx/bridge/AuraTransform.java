package dev.onyx.bridge;

import java.lang.classfile.*;
import java.lang.classfile.attribute.CodeAttribute;
import java.lang.classfile.instruction.ConstantInstruction;
import java.lang.classfile.instruction.InvokeInstruction;
import java.lang.classfile.instruction.FieldInstruction;
import java.lang.classfile.instruction.ReturnInstruction;
import java.lang.constant.ClassDesc;
import java.lang.constant.MethodTypeDesc;
import java.util.*;
import static java.lang.constant.ConstantDescs.*;


public final class AuraTransform {
    public static final String[] TARGETS = {
        "net/minecraft/client/Minecraft", "net/minecraft/client/player/LocalPlayer",
        "net/minecraft/client/player/KeyboardInput", "net/minecraft/world/entity/Entity",
        "net/minecraft/world/entity/LivingEntity", "net/minecraft/world/entity/player/Player",
        "net/minecraft/network/Connection", "net/minecraft/client/multiplayer/ClientPacketListener",
        "net/minecraft/client/renderer/entity/LivingEntityRenderer",
        "net/minecraft/client/renderer/ItemInHandRenderer",
        "net/minecraft/network/PacketProcessor$ListenerAndPacket",
        "net/minecraft/world/entity/player/Inventory",
        "net/minecraft/client/multiplayer/MultiPlayerGameMode",
        "net/minecraft/client/DeltaTracker$Timer",
        "net/minecraft/client/renderer/entity/player/AvatarRenderer"
    };
    private static final ClassDesc AURA = ClassDesc.of("dev.onyx.bridge.AuraBridge");
    private static final ClassDesc HAND = ClassDesc.of("dev.onyx.bridge.HandAccess");
    private static final ClassDesc VEC = ClassDesc.of("net.minecraft.world.phys.Vec3");
    private static final ClassDesc INPUT = ClassDesc.of("net.minecraft.world.entity.player.Input");
    private static final String HAND_ITEM = "(Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/world/item/ItemStack;Lnet/minecraft/world/item/ItemDisplayContext;Lcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/SubmitNodeCollector;I)V";
    private static final String KNOCKBACK = "(Lnet/minecraft/world/entity/Entity;FLnet/minecraft/world/phys/Vec3;Lnet/minecraft/world/damagesource/DamageSource;FZ)V";
    private static final String FLUID_TRAVEL = "(Lnet/minecraft/world/phys/Vec3;DZD)V";
    private static Map<String, String> methods(int target) {
        return switch (target) {
            case 0 -> Map.of("tick", "()V", "updateLevelInEngines", "(Lnet/minecraft/client/multiplayer/ClientLevel;Z)V", "handleKeybinds", "()V", "continueAttack", "(Z)V");
            case 1 -> Map.of("tick", "()V", "sendPosition", "()V", "aiStep", "()V", "shouldStopRunSprinting", "()Z",
                    "sendIsSprintingIfNeeded", "()V", "canStartSprinting", "()Z",
                    "crit", "(Lnet/minecraft/world/entity/Entity;)V");
            case 2 -> Map.of("tick", "()V");
            case 3 -> Map.of("moveRelative", "(FLnet/minecraft/world/phys/Vec3;)V", "getBlockJumpFactor", "()F", "isSteppingCarefully", "()Z");
            case 4 -> Map.of("jumpFromGround", "()V", "updateFallFlyingMovement", "(Lnet/minecraft/world/phys/Vec3;)Lnet/minecraft/world/phys/Vec3;",
                    "travelInWater", FLUID_TRAVEL, "travelInLava", FLUID_TRAVEL);
            case 5 -> Map.of("causeExtraKnockback", KNOCKBACK, "doSweepAttack", "(Lnet/minecraft/world/entity/Entity;FLnet/minecraft/world/damagesource/DamageSource;F)V", "isStayingOnGroundSurface", "()Z",
                    "maybeBackOffFromEdge", "(Lnet/minecraft/world/phys/Vec3;Lnet/minecraft/world/entity/MoverType;)Lnet/minecraft/world/phys/Vec3;",
                    "makeStuckInBlock", "(Lnet/minecraft/world/level/block/state/BlockState;Lnet/minecraft/world/phys/Vec3;)V",
                    "isPushedByFluid", "()Z", "getBlockSpeedFactor", "()F",
                    "onAboveBubbleColumn", "(ZLnet/minecraft/core/BlockPos;)V", "onInsideBubbleColumn", "(Z)V");
            case 6 -> Map.of("send", "(Lnet/minecraft/network/protocol/Packet;Lio/netty/channel/ChannelFutureListener;Z)V",
                    "genericsFtw", "(Lnet/minecraft/network/protocol/Packet;Lnet/minecraft/network/PacketListener;)V",
                    "connect", "(Ljava/net/InetSocketAddress;Lnet/minecraft/server/network/EventLoopGroupHolder;Lnet/minecraft/network/Connection;)Lio/netty/channel/ChannelFuture;");
            case 7 -> Map.of("handleMovePlayer", "(Lnet/minecraft/network/protocol/game/ClientboundPlayerPositionPacket;)V");
            case 8 -> Map.of("extractRenderState", "(Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/client/renderer/entity/state/LivingEntityRenderState;F)V");
            case 9 -> Map.of("submitArmWithItem", "(Lnet/minecraft/client/player/AbstractClientPlayer;FFLnet/minecraft/world/InteractionHand;FLnet/minecraft/world/item/ItemStack;FLcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/SubmitNodeCollector;I)V",
                    "renderItem", HAND_ITEM);
            case 10 -> Map.of("handle", "()V");
            case 11 -> Map.of("tick", "()V", "getSelectedItem", "()Lnet/minecraft/world/item/ItemStack;",
                    "setSelectedItem", "(Lnet/minecraft/world/item/ItemStack;)Lnet/minecraft/world/item/ItemStack;", "removeFromSelected", "(Z)Lnet/minecraft/world/item/ItemStack;");
            case 12 -> Map.of("ensureHasSentCarriedItem", "()V");
            case 13 -> Map.of("advanceGameTime", "(J)I");
            case 14 -> Map.of("renderHand", "(Lcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/SubmitNodeCollector;ILnet/minecraft/resources/Identifier;Lnet/minecraft/client/model/geom/ModelPart;Z)V");
            default -> throw new IllegalArgumentException("Unknown combat class");
        };
    }
    public static byte[] transform(byte[] original) {
        var cf = ClassFile.of(ClassFile.ClassHierarchyResolverOption.of(
                ClassHierarchyResolver.ofResourceParsing(AuraTransform.class.getClassLoader())));
        var model = cf.parse(original);
        int target = Arrays.asList(TARGETS).indexOf(model.thisClass().asInternalName());
        var expected = methods(target);
        Set<String> changed = new HashSet<>();
        byte[] result = cf.transformClass(model, (builder, element) -> {
            if (!(element instanceof MethodModel method) || !method.methodType().equalsString(expected.getOrDefault(method.methodName().stringValue(), ""))) {
                builder.with(element); return;
            }
            String name = method.methodName().stringValue();
            int[] sites = {0}, renderItems = {0}, handPoses = {0}, useChecks = {0}, exact = {0};
            builder.transformMethod(method, (mb, part) -> {
                if (!(part instanceof CodeModel code)) { mb.with(part); return; }

                final int scratch = code instanceof CodeAttribute attribute ? attribute.maxLocals() : 64;
                mb.withCode(cb -> {
                    if (target == 0 && name.equals("tick")) { call(cb, "gameTick"); ++sites[0]; }
                    if (target == 0 && name.equals("continueAttack")) {
                        cb.invokestatic(AURA,"bedMining",MethodTypeDesc.of(CD_boolean)).ifThen(body -> body.return_());
                        ++sites[0];
                    }
                    if (target == 0 && name.equals("updateLevelInEngines")) { call(cb, "worldChange"); ++sites[0]; }
                    if (target == 1 && name.equals("crit")) {
                        cb.aload(1).invokestatic(AURA, "vanillaCrit", MethodTypeDesc.of(CD_boolean, CD_Object))
                                .ifThen(body -> body.return_());
                        ++sites[0];
                    }
                    if (target == 1 && (name.equals("tick") || name.equals("sendPosition"))) {
                        objectCall(cb, name.equals("tick") ? "tick" : "sendPre", 0); ++sites[0];
                    }
                    if (target == 5 && name.equals("makeStuckInBlock")) {

                        cb.aload(0).aload(1).invokestatic(AURA, "noSlowStuck", MethodTypeDesc.of(CD_boolean, CD_Object, CD_Object))
                                .ifThen(body -> body.return_());
                        ++sites[0];
                    }
                    if (target == 5 && (name.equals("onAboveBubbleColumn") || name.equals("onInsideBubbleColumn"))) {

                        cb.aload(0);
                        if (name.equals("onInsideBubbleColumn")) cb.iconst_1(); else cb.iconst_0();
                        cb.invokestatic(AURA, "noSlowBubble", MethodTypeDesc.of(CD_boolean, CD_Object, CD_boolean))
                                .ifThen(body -> body.return_());
                        ++sites[0];
                    }
                    if (target == 6 && name.equals("send")) {



                        cb.aload(0).aload(1).aload(2).iload(3)
                                .invokestatic(AURA, "outgoing", MethodTypeDesc.of(CD_boolean, CD_Object, CD_Object, CD_Object, CD_boolean))
                                .ifThen(body -> body.return_()); ++sites[0];
                    }
                    cb.transform(code, (CodeTransform) (body, instruction) -> {
                        if (target == 6 && name.equals("connect") && instruction instanceof InvokeInstruction i
                                && i.owner().asInternalName().equals("io/netty/bootstrap/Bootstrap")
                                && i.name().equalsString("connect")
                                && i.type().equalsString("(Ljava/net/InetAddress;I)Lio/netty/channel/ChannelFuture;")) {
                            body.invokestatic(ClassDesc.of("dev.onyx.bridge.AccountProxy"), "connect",
                                MethodTypeDesc.ofDescriptor("(Lio/netty/bootstrap/Bootstrap;Ljava/net/InetAddress;I)Lio/netty/channel/ChannelFuture;"));
                            ++sites[0]; return;
                        }
                        if ((target == 10 || (target == 6 && name.equals("genericsFtw")))
                                && instruction instanceof InvokeInstruction i
                                && i.owner().asInternalName().equals("net/minecraft/network/protocol/Packet")
                                && i.name().equalsString("handle") && i.type().equalsString("(Lnet/minecraft/network/PacketListener;)V")) {

                            body.dup2().invokestatic(AURA, "receive", MethodTypeDesc.of(CD_boolean, CD_Object, CD_Object))
                                    .ifThenElse(cancel -> cancel.pop2(), pass -> pass.with(instruction));
                            ++sites[0]; return;
                        }
                        if (instruction instanceof ReturnInstruction ret) {
                            if (target == 4 && name.equals("jumpFromGround")) {objectCall(body,"afterJump",0);++sites[0];}
                            if (target == 5 && name.equals("isStayingOnGroundSurface")) {
                                body.aload(0).invokestatic(AURA,"safeWalk",MethodTypeDesc.of(CD_boolean,CD_boolean,CD_Object));++sites[0];
                            }

                            if (target == 5 && name.equals("isPushedByFluid")) {
                                body.aload(0).invokestatic(AURA,"noSlowPush",MethodTypeDesc.of(CD_boolean,CD_boolean,CD_Object));++sites[0];
                            }
                            if (target == 5 && name.equals("getBlockSpeedFactor")) { floatCall(body, "noSlowSpeed"); ++sites[0]; }
                            if (target == 3 && name.equals("getBlockJumpFactor")) { floatCall(body, "noSlowJump"); ++sites[0]; }
                            if (target == 3 && name.equals("isSteppingCarefully")) {
                                body.aload(0).invokestatic(AURA,"noSlowCareful",MethodTypeDesc.of(CD_boolean,CD_boolean,CD_Object));++sites[0];
                            }
                            if (target == 1 && name.equals("tick")) { objectCall(body, "postTick", 0); ++sites[0]; }
                            if (target == 1 && name.equals("shouldStopRunSprinting")) {
                                body.invokestatic(AURA, "stopSprint", MethodTypeDesc.of(CD_boolean, CD_boolean)); ++sites[0];
                            }
                            if (target == 6 && name.equals("send")) { objectCall(body, "packet", 1); ++sites[0]; }
                            if (target == 7 && name.equals("handleMovePlayer")) { objectCall(body, "position", 1); ++sites[0]; }
                            if (target == 8) {
                                body.aload(1).aload(2).fload(3).invokestatic(AURA, "model", MethodTypeDesc.of(CD_void, CD_Object, CD_Object, CD_float)); ++sites[0];
                            }
                        }
                        if (target == 0 && name.equals("handleKeybinds") && instruction instanceof InvokeInstruction i
                                && i.owner().asInternalName().equals("net/minecraft/client/multiplayer/MultiPlayerGameMode")
                                && i.name().equalsString("releaseUsingItem") && i.type().equalsString("(Lnet/minecraft/world/entity/player/Player;)V")) {
                            body.invokestatic(AURA, "releaseUse", MethodTypeDesc.of(CD_void, CD_Object, CD_Object)); ++sites[0];
                            return;
                        }
                        if (target == 9 && instruction instanceof InvokeInstruction render
                                && render.owner().asInternalName().equals(TARGETS[9]) && render.name().equalsString("renderItem")
                                && render.type().equalsString("(Lnet/minecraft/world/entity/LivingEntity;Lnet/minecraft/world/item/ItemStack;Lnet/minecraft/world/item/ItemDisplayContext;Lcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/SubmitNodeCollector;I)V")
                                && ++renderItems[0] == 2) {

                            body.aload(1).aload(4).aload(6).fload(5).aload(8).invokestatic(AURA, "blockPose",
                                    MethodTypeDesc.of(CD_void, CD_Object, CD_Object, CD_Object, CD_float, CD_Object)); ++sites[0];
                        }





                        if(target==13 && instruction instanceof InvokeInstruction mspt
                                && mspt.name().equalsString("apply") && mspt.type().equalsString("(F)F")) {
                            body.with(instruction).invokestatic(AURA,"tickMspt",MethodTypeDesc.of(CD_float,CD_float));
                            ++sites[0]; return;
                        }
                        if(target==12 && instruction instanceof InvokeInstruction slot && slot.owner().asInternalName().equals(TARGETS[11])
                                && slot.name().equalsString("getSelectedSlot") && slot.type().equalsString("()I")) {
                            body.dup().with(instruction).swap().invokestatic(AURA,"scaffoldSlot",MethodTypeDesc.of(CD_int,CD_int,CD_Object));++sites[0];return;
                        }
                        if (target == 14 && instruction instanceof InvokeInstruction arm
                                && arm.owner().asInternalName().equals("net/minecraft/client/renderer/SubmitNodeCollector")
                                && arm.name().equalsString("submitModelPart")
                                && arm.type().equalsString("(Lnet/minecraft/client/model/geom/ModelPart;Lcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/rendertype/RenderType;IILnet/minecraft/client/renderer/texture/TextureAtlasSprite;)V")) {



                            body.invokestatic(HAND, "submitArm", MethodTypeDesc.ofDescriptor(
                                    "(Lnet/minecraft/client/renderer/SubmitNodeCollector;Lnet/minecraft/client/model/geom/ModelPart;Lcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/rendertype/RenderType;IILnet/minecraft/client/renderer/texture/TextureAtlasSprite;)V"));
                            ++sites[0]; return;
                        }
                        if (target == 9 && name.equals("renderItem") && instruction instanceof InvokeInstruction submit
                                && submit.owner().asInternalName().equals("net/minecraft/client/renderer/item/ItemStackRenderState")
                                && submit.name().equalsString("submit")
                                && submit.type().equalsString("(Lcom/mojang/blaze3d/vertex/PoseStack;Lnet/minecraft/client/renderer/SubmitNodeCollector;III)V")) {




                            body.aload(7).aload(4).invokestatic(HAND, "outlineColor",
                                    MethodTypeDesc.of(CD_int, CD_int, CD_Object, CD_Object));
                            ++sites[0];
                        }
                        if (target == 5 && name.equals("maybeBackOffFromEdge") && instruction instanceof InvokeInstruction fall
                                && fall.name().equalsString("canFallAtLeast") && fall.type().equalsString("(DDD)Z")) {


                            body.dstore(scratch + 4).dstore(scratch + 2).dstore(scratch)
                                    .dload(scratch).dload(scratch + 2).dload(scratch + 4).with(instruction)
                                    .aload(0).dload(scratch).dload(scratch + 2).dload(scratch + 4)
                                    .invokestatic(AURA, "edgeFall", MethodTypeDesc.of(CD_boolean, CD_boolean, CD_Object, CD_double, CD_double, CD_double));
                            ++sites[0]; ++exact[0]; return;
                        }
                        body.with(instruction);

                        if (target == 4 && name.equals("travelInLava") && instruction instanceof ConstantInstruction constant
                                && constant.constantValue() instanceof Float value && value == 0.02f) {
                            floatCall(body, "noSlowLava"); ++sites[0]; ++exact[0];
                        }
                        if (target == 9 && name.equals("submitArmWithItem") && instruction instanceof InvokeInstruction push
                                && push.owner().asInternalName().equals("com/mojang/blaze3d/vertex/PoseStack")
                                && push.name().equalsString("pushPose") && push.type().equalsString("()V")) {





                            body.aload(8).aload(1).aload(4).aload(6).fload(5).invokestatic(HAND, "pose",
                                    MethodTypeDesc.of(CD_void, CD_Object, CD_Object, CD_Object, CD_Object, CD_float));


                            body.fload(5).aload(6).invokestatic(HAND, "vanillaSwing",
                                    MethodTypeDesc.of(CD_float, CD_float, CD_Object)).fstore(5);
                            body.fload(7).aload(6).invokestatic(HAND, "vanillaEquip",
                                    MethodTypeDesc.of(CD_float, CD_float, CD_Object)).fstore(7);
                            ++handPoses[0];
                        }
                        if (target == 9 && name.equals("submitArmWithItem") && instruction instanceof InvokeInstruction use
                                && use.owner().asInternalName().equals("net/minecraft/client/player/AbstractClientPlayer")) {




                            if (use.name().equalsString("isUsingItem") && use.type().equalsString("()Z")) {
                                body.aload(1).aload(4).aload(6).invokestatic(HAND, "vanillaUsing",
                                        MethodTypeDesc.of(CD_boolean, CD_boolean, CD_Object, CD_Object, CD_Object));
                                ++useChecks[0];
                            } else if (use.name().equalsString("getUseItemRemainingTicks") && use.type().equalsString("()I")) {
                                body.invokestatic(HAND, "vanillaUseTicks", MethodTypeDesc.of(CD_int, CD_int));
                            } else if (use.name().equalsString("getUsedItemHand") && use.type().equalsString("()Lnet/minecraft/world/InteractionHand;")) {
                                body.aload(4).invokestatic(HAND, "vanillaUsedHand", MethodTypeDesc.of(CD_Object, CD_Object, CD_Object))
                                        .checkcast(ClassDesc.of("net.minecraft.world.InteractionHand"));
                            }
                        }
                        if(target==11 && instruction instanceof FieldInstruction f && f.opcode()==Opcode.GETFIELD
                                && f.owner().asInternalName().equals(TARGETS[11]) && f.name().equalsString("selected") && f.type().equalsString("I")) {
                            body.aload(0).invokestatic(AURA,"scaffoldSlot",MethodTypeDesc.of(CD_int,CD_int,CD_Object));++sites[0];
                        }
                        if (!(instruction instanceof InvokeInstruction i)) return;

                        if (target == 4 && name.equals("travelInWater") && i.name().equalsString("getAttributeValue")
                                && i.type().equalsString("(Lnet/minecraft/core/Holder;)D")) {
                            body.aload(0).invokestatic(AURA, "noSlowWater", MethodTypeDesc.of(CD_double, CD_double, CD_Object));
                            ++sites[0]; ++exact[0];
                        }
                        if(target==1 && name.equals("sendIsSprintingIfNeeded") && i.name().equalsString("isSprinting") && i.type().equalsString("()Z")) {
                            body.aload(0).invokestatic(AURA,"networkSprint",MethodTypeDesc.of(CD_boolean,CD_boolean,CD_Object));++sites[0];
                        }
                        if(target==1 && (name.equals("canStartSprinting") || name.equals("shouldStopRunSprinting")) && i.name().equalsString("hasForwardImpulse") && i.type().equalsString("()Z")) {
                            body.aload(0).invokestatic(AURA,"omniSprint",MethodTypeDesc.of(CD_boolean,CD_boolean,CD_Object));++sites[0];
                        }
                        String invoked = i.name().stringValue(), type = i.type().stringValue();
                        if (target == 1 && name.equals("sendPosition") && i.owner().asInternalName().equals(TARGETS[target])
                                && type.equals("()F") && (invoked.equals("getYRot") || invoked.equals("getXRot"))) {
                            floatCall(body, invoked.equals("getYRot") ? "networkYaw" : "networkPitch"); ++sites[0];
                        }
                        if (target == 1 && name.equals("aiStep") && type.equals("()Z") && (invoked.equals("canStartSprinting") || invoked.equals("sprint"))) {
                            body.invokestatic(AURA, "sprint", MethodTypeDesc.of(CD_boolean, CD_boolean)); ++sites[0];
                        }
                        if (target == 2 && i.opcode() == Opcode.INVOKESPECIAL && invoked.equals("<init>")
                                && i.owner().asInternalName().equals("net/minecraft/world/entity/player/Input") && type.equals("(ZZZZZZZ)V")) {
                            body.invokestatic(AURA, "input", MethodTypeDesc.of(INPUT, INPUT)); ++sites[0];


                            body.invokestatic(ClassDesc.of("dev.onyx.bridge.CameraAccess"), "input", MethodTypeDesc.of(INPUT, INPUT));
                        }
                        if ((target == 3 || target == 4 || target == 5) && i.owner().asInternalName().equals(TARGETS[target])
                                && type.equals("()F") && invoked.equals("getYRot")) {
                            floatCall(body, target == 5 ? "sendYaw" : "moveYaw"); ++sites[0];
                        }
                        if (target == 4 && name.equals("updateFallFlyingMovement")) {
                            if (invoked.equals("getXRot") && type.equals("()F")) { floatCall(body, "movePitch"); ++sites[0]; }
                            if (invoked.equals("getLookAngle") && type.equals("()Lnet/minecraft/world/phys/Vec3;")) {
                                body.aload(0).invokestatic(AURA, "look", MethodTypeDesc.of(VEC, VEC, CD_Object)); ++sites[0];
                            }
                        }
                    });
                });
            });
            if (target == 6 && name.equals("connect") && sites[0] != 1)
                throw new IllegalStateException("Expected one proxy connect hook site");
            if ((target == 10 || (target == 6 && name.equals("genericsFtw"))) && sites[0] != 1)
                throw new IllegalStateException("Expected one packet ingress hook site");
            if (target == 9 && name.equals("submitArmWithItem") && renderItems[0] != 2)
                throw new IllegalStateException("Expected two hand renderItem sites");
            if (target == 9 && name.equals("submitArmWithItem") && handPoses[0] != 1)
                throw new IllegalStateException("Expected one hand pushPose site");
            if (target == 9 && name.equals("submitArmWithItem") && useChecks[0] != 2)
                throw new IllegalStateException("Expected two hand isUsingItem sites");
            if (target == 9 && name.equals("renderItem") && sites[0] != 1)
                throw new IllegalStateException("Expected one hand item outline site");
            if (target == 14 && sites[0] != 1)
                throw new IllegalStateException("Expected one hand arm submit site");
            if (target == 5 && name.equals("maybeBackOffFromEdge") && exact[0] != 3)
                throw new IllegalStateException("Expected three edge checks, found " + exact[0]);
            if (target == 4 && (name.equals("travelInWater") || name.equals("travelInLava")) && exact[0] != 1)
                throw new IllegalStateException("Expected one fluid speed site in " + name + ", found " + exact[0]);
            if (sites[0] == 0) throw new IllegalStateException("Missing combat hook site: " + model.thisClass().asInternalName() + "." + name);
            changed.add(name);
        });
        if (!changed.equals(expected.keySet())) throw new IllegalStateException("Combat hook methods missing in " + model.thisClass().asInternalName() + ": " + changed);


        for (var method : cf.parse(result).methods()) {
            String name = method.methodName().stringValue();
            if (!method.methodType().equalsString(expected.getOrDefault(name, ""))) continue;
            Set<String> callbacks = new HashSet<>();
            for (var code : method.code().stream().toList()) for (var instruction : code)
                if (instruction instanceof InvokeInstruction i && (i.owner().asInternalName().equals("dev/onyx/bridge/AuraBridge")
                        || i.owner().asInternalName().equals("dev/onyx/bridge/AccountProxy")))
                    callbacks.add(i.name().stringValue());
            if (!callbacks.equals(required(target, name)))
                throw new IllegalStateException("Incomplete combat hooks in " + model.thisClass().asInternalName() + "." + name + ": " + callbacks);
        }
        return result;
    }
    private static Set<String> required(int target, String method) {
        return switch (target) {
            case 0 -> Set.of(method.equals("tick") ? "gameTick" : method.equals("handleKeybinds") ? "releaseUse" : method.equals("continueAttack") ? "bedMining" : "worldChange");
            case 1 -> switch (method) {
                case "tick" -> Set.of("tick", "postTick");
                case "sendPosition" -> Set.of("sendPre", "networkYaw", "networkPitch");
                case "aiStep" -> Set.of("sprint");
                case "sendIsSprintingIfNeeded" -> Set.of("networkSprint");
                case "canStartSprinting" -> Set.of("omniSprint");
                case "crit" -> Set.of("vanillaCrit");
                default -> Set.of("stopSprint", "omniSprint");
            };
            case 2 -> Set.of("input");
            case 3 -> switch (method) {
                case "getBlockJumpFactor" -> Set.of("noSlowJump");
                case "isSteppingCarefully" -> Set.of("noSlowCareful");
                default -> Set.of("moveYaw");
            };
            case 4 -> switch (method) {
                case "jumpFromGround" -> Set.of("moveYaw", "afterJump");
                case "travelInWater" -> Set.of("noSlowWater");
                case "travelInLava" -> Set.of("noSlowLava");
                default -> Set.of("look", "movePitch");
            };
            case 5 -> switch (method) {
                case "isStayingOnGroundSurface" -> Set.of("safeWalk");
                case "maybeBackOffFromEdge" -> Set.of("edgeFall");
                case "makeStuckInBlock" -> Set.of("noSlowStuck");
                case "isPushedByFluid" -> Set.of("noSlowPush");
                case "getBlockSpeedFactor" -> Set.of("noSlowSpeed");
                case "onAboveBubbleColumn", "onInsideBubbleColumn" -> Set.of("noSlowBubble");
                default -> Set.of("sendYaw");
            };
            case 11, 12 -> Set.of("scaffoldSlot");
            case 13 -> Set.of("tickMspt");
            case 6 -> method.equals("send") ? Set.of("packet", "outgoing") : method.equals("connect") ? Set.of("connect") : Set.of("receive");
            case 10 -> Set.of("receive");
            case 7 -> Set.of("position");
            case 8 -> Set.of("model");
            case 9 -> method.equals("renderItem") ? Set.of() : Set.of("blockPose");
            case 14 -> Set.of();
            default -> throw new IllegalArgumentException("Unknown target");
        };
    }
    private static void call(CodeBuilder cb, String method) { cb.invokestatic(AURA, method, MethodTypeDesc.of(CD_void)); }
    private static void objectCall(CodeBuilder cb, String method, int slot) {
        cb.aload(slot).invokestatic(AURA, method, MethodTypeDesc.of(CD_void, CD_Object));
    }
    private static void floatCall(CodeBuilder cb, String method) {
        cb.aload(0).invokestatic(AURA, method, MethodTypeDesc.of(CD_float, CD_float, CD_Object));
    }
}
