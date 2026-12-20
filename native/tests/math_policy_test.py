#!/usr/bin/env python3
"""Guard application math ownership; SDK internals and test oracles are separate."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
# Include function pointers; exclude members such as shz_sincos_t.sin.
# Strip comments/literals, retaining line numbers for diagnostics.
ignored = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
scalar = r'(?:sin|cos|tan|asin|acos|atan|atan2|sqrt|pow|exp|exp2|log|log2|log10|fmod|remainder|fabs|floor|ceil|trunc|round|fmin|fmax|hypot|ldexp|frexp|copysign|fma|modf)(?:f|l)?'
legacy = re.compile(r'\b(?:(?:__builtin_)?' + scalar + r'|mat_\w+|vec_\w+|fipr(?:_magnitude_sqr)?|f(?:i?sin|i?cos|i?tan|sqrt|rsqrt|sincosr?)|shz_kos_matrix_(?:import|export))\b')
paths = []
for tree in ('native/src', 'native/include', 'dreamcast/src', 'dreamcast/include'):
    paths.extend(p for p in (root / tree).rglob('*') if p.suffix in ('.c', '.h', '.inc'))
# Optionally audit the generated runtime sources used for this build.
for directory in sys.argv[1:]:
    paths.extend(p for p in Path(directory).rglob('*') if p.suffix in ('.c', '.h', '.inc'))
errors = []
for path in sorted(paths):
    code = ignored.sub(lambda m: ''.join('\n' if c == '\n' else ' ' for c in m[0]), path.read_text())
    for match in legacy.finditer(code):
        before = code[:match.start()].rstrip()
        if before.endswith('.') or before.endswith('->'):
            continue
        errors.append(f'{path}:{code.count(chr(10), 0, match.start()) + 1}: {match[0]}')
if errors:
    print('\n'.join(errors), file=sys.stderr)
    sys.exit(1)
print(f'MATH POLICY PASS application_files={len(paths)} legacy_math_identifiers=0')
