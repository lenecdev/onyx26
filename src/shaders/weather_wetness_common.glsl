

float groundSource(float source, float receiving) {
    if (source == unknownHeight) return 0.0;
    float rise = source - receiving;


    return 1.0 - smoothstep(1.5, 3.5, rise);
}
float filteredGroundSource(vec2 relative, float receiving) {
    vec2 f = fract(frame.camera.xz + relative - 0.5);
    vec2 corner = relative - f;
    vec4 weights = vec4(
        groundSource(columnHeight(corner), receiving),
        groundSource(columnHeight(corner + vec2(1, 0)), receiving),
        groundSource(columnHeight(corner + vec2(0, 1)), receiving),
        groundSource(columnHeight(corner + vec2(1, 1)), receiving));
    vec2 blend = f * f * (3.0 - 2.0 * f);
    return mix(mix(weights.x, weights.y, blend.x),
               mix(weights.z, weights.w, blend.x), blend.y);
}






vec2 surfaceWater(vec3 point, vec2 world, float amount, float exposed) {
    if (exposed >= 0.999) return vec2(1.0, amount);


    vec2 broad = vec2(valueNoise(world / 8.0 + vec2(13, 29), 512u),
                      valueNoise(world / 8.0 + vec2(37, 61), 512u)) - 0.5;
    vec2 detail = vec2(valueNoise(world / 4.0 + vec2(71, 17), 1024u),
                       valueNoise(world / 4.0 + vec2(19, 53), 1024u)) - 0.5;
    vec2 samplePoint = point.xz + broad * 4.0 + detail * 1.4;
    vec2 fraction = fract(frame.camera.xz + samplePoint);
    vec2 origin = samplePoint - fraction;
    float receiving = frame.camera.y + point.y;
    float shelterTop = columnHeight(point.xz);
    float feed = 0.0;
    float total = 0.0;
    const float radius = 10.0;
    for (int y = -10; y <= 10; ++y)
        for (int x = -10; x <= 10; ++x) {
            vec2 offset = vec2(x, y) + 0.5 - fraction;
            float kernel = max(0.0, 1.0 - dot(offset, offset) / (radius * radius));


            float weight = kernel * kernel * kernel;
            if (weight <= 0.0) continue;
            float source = columnHeight(origin + vec2(x, y) + 0.5);
            float open = groundSource(source, receiving);


            if (shelterTop > receiving + 0.5)
                open *= 1.0 - smoothstep(shelterTop - 0.75, shelterTop - 0.25, source);
            feed += open * weight;
            total += weight;
        }
    float coverage = feed / max(total, 0.001);

    float dryThreshold = 0.68
        + (valueNoise(world / 8.0 + vec2(83, 11), 512u) - 0.5) * 0.14
        + (valueNoise(world / 4.0 + vec2(23, 97), 1024u) - 0.5) * 0.06;
    float dry = smoothstep(dryThreshold - 0.045, dryThreshold + 0.045, 1.0 - coverage);
    float runoff = 1.0 - dry;
    float wet = max(exposed, runoff);
    return vec2(wet, wet * amount);
}
