#!/usr/bin/env python3
"""Verify and fingerprint the selected headers/archive before rebuilding users."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

sdk = Path(sys.argv[1]).resolve()
revision = sys.argv[2]
output = Path(sys.argv[3])
upstream = sdk / 'addons/libsh4zam/upstream'
head = subprocess.check_output(['git', '-C', str(upstream), 'rev-parse', 'HEAD'], text=True).strip()
if head != revision:
    raise SystemExit(f'DotRDC requires SH4ZAM {revision}; found {head}')
status = subprocess.check_output(['git', '-C', str(upstream), 'status', '--porcelain',
                                  '--untracked-files=all', '--ignore-submodules=none'], text=True)
if status.strip():
    raise SystemExit('DotRDC requires pristine SH4ZAM source; preserve and reconcile local edits')
subprocess.run([sys.executable, '-B', str(sdk / 'utils/check-sh4zam-source.py')], check=True)
library = sdk / 'addons/lib/dreamcast/libsh4zam.a'
inputs = [library, sdk / 'utils/check-sh4zam-source.py']
inputs += sorted(p for p in (upstream / 'include').rglob('*') if p.is_file())
identity = dict(sdk=str(sdk), upstream_head=head, source_policy='pristine',
               files={str(p.relative_to(sdk)): hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs})
text = json.dumps(identity, indent=2) + '\n'
output.parent.mkdir(parents=True, exist_ok=True)
if not output.exists() or output.read_text() != text:
    output.write_text(text)

# Optional post-link check: kos-cc can append its own math archive through
# KOS_LIBS even when the explicit application link inputs select ours.
if len(sys.argv) > 4:
    link_map = Path(sys.argv[4]).read_text()
    libraries = [Path(line[5:].strip()).resolve() for line in link_map.splitlines()
                 if line.startswith('LOAD ') and line.rstrip().endswith('/libsh4zam.a')]
    if not libraries or any(path != library for path in libraries):
        raise SystemExit(f'Mixed or missing SH4ZAM archive in link map: {libraries}')
    print(f'SH4ZAM link: selected archive only ({len(libraries)} link positions)')
