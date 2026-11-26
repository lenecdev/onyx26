package dev.onyx.bridge;

import com.mojang.blaze3d.vertex.VertexConsumer;










public final class GuiAnimationsFade implements VertexConsumer {
    private VertexConsumer out;
    private float alpha = 1f;
    private boolean premultiplied;





    VertexConsumer wrap(VertexConsumer target, float factor, boolean premultipliedAlpha) {
        out = target;
        alpha = factor;
        premultiplied = premultipliedAlpha;
        return this;
    }

    @Override
    public VertexConsumer addVertex(float x, float y, float z) {
        out.addVertex(x, y, z);
        return this;
    }

    @Override
    public VertexConsumer setColor(int red, int green, int blue, int alphaChannel) {
        if (premultiplied) {
            red = Math.round(red * alpha);
            green = Math.round(green * alpha);
            blue = Math.round(blue * alpha);
        }
        out.setColor(red, green, blue, Math.round(alphaChannel * alpha));
        return this;
    }

    @Override
    public VertexConsumer setColor(int argb) {
        return setColor(argb >> 16 & 0xFF, argb >> 8 & 0xFF, argb & 0xFF, argb >>> 24);
    }

    @Override
    public VertexConsumer setUv(float u, float v) {
        out.setUv(u, v);
        return this;
    }

    @Override
    public VertexConsumer setUv1(int u, int v) {
        out.setUv1(u, v);
        return this;
    }

    @Override
    public VertexConsumer setUv2(int u, int v) {
        out.setUv2(u, v);
        return this;
    }

    @Override
    public VertexConsumer setNormal(float x, float y, float z) {
        out.setNormal(x, y, z);
        return this;
    }

    @Override
    public VertexConsumer setLineWidth(float width) {
        out.setLineWidth(width);
        return this;
    }
}
