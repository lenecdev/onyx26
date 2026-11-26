#!/usr/bin/env python3
"""Embed the Java bridge without distributing or depending on Minecraft code."""
from pathlib import Path
import sys
source, output = map(Path, sys.argv[1:3])
symbol = sys.argv[3] if len(sys.argv) > 3 else 'bridge_bytes'
if not symbol.isidentifier():
    raise ValueError('Invalid C++ symbol')
data = source.read_bytes()
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text('#pragma once\nnamespace onyx { inline constexpr unsigned char ' + symbol + '[] = {\n' +
                  ','.join(str(b) for b in data) + '\n}; }\n')
