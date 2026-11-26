#!/usr/bin/env python3
"""Embed only the explicitly compiled stateless Onyx JVM adapters, not gameplay or Minecraft artifacts."""
from pathlib import Path
import sys

root, output = map(Path, sys.argv[1:3])
classes = []
for name in sys.argv[3:]:
    path = root / 'dev/onyx/bridge' / (name + '.class')
    classes.append((name, path.read_bytes()))
parts = ['#pragma once\n#include <cstddef>\nnamespace onyx {\n']
for i, (_, data) in enumerate(classes):
    parts.append(f'inline constexpr unsigned char aura_class_{i}[] = {{' + ','.join(map(str, data)) + '};\n')
parts.append('struct EmbeddedAuraClass { const char* name; const unsigned char* bytes; std::size_t size; };\n')
parts.append('inline constexpr EmbeddedAuraClass aura_classes[] = {\n')
for i, (name, _) in enumerate(classes):
    parts.append(f'{{"dev/onyx/bridge/{name}", aura_class_{i}, sizeof(aura_class_{i})}},\n')
parts.append('};\n}\n')
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(''.join(parts), encoding='utf-8')
