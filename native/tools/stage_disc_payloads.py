#!/usr/bin/env python3
"""Stage a disc for mkdcdisc with one ISO extent for identical files."""
import argparse
from hashlib import file_digest
import json
import os
from pathlib import Path
import re
import shutil
from tempfile import TemporaryDirectory


MODEL_FILE = re.compile(r'PRM\d{3}\.(CHK|ANM|NML|SHD|CL4|AL4|NL4|SL4)')


def stage(source, destination, model_manifest):
    if not source.is_dir() or destination.exists() or destination.is_relative_to(source):
        raise ValueError('Use an existing source disc and a new staging directory outside it')
    admitted = None
    if model_manifest:
        assets = json.loads(model_manifest.read_text())['assets']
        admitted = {f'ASSETS/{row["path"]}' for row in assets.values()}
        missing = sorted(name for name in admitted if not (source / name).is_file())
        if missing:
            raise ValueError(f'Model manifest is missing its files: {missing}')

    destination.parent.mkdir(parents=True, exist_ok=True)
    by_size = {}
    canonical = {}
    aliases = {}
    omitted = []
    saved_bytes = 0
    with TemporaryDirectory(dir=destination.parent) as tmp:
        output = Path(tmp) / 'disc'
        output.mkdir()
        for path in sorted(source.rglob('*')):
            relative = path.relative_to(source)
            target = output / relative
            if path.is_dir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            if not path.is_file():
                raise ValueError(f'Unsupported disc entry: {relative}')
            if (admitted is not None and relative.parent == Path('ASSETS') and
                    MODEL_FILE.fullmatch(path.name) and relative.as_posix() not in admitted):
                omitted.append((relative.as_posix(), path.stat().st_size))
                continue
            by_size.setdefault(path.stat().st_size, []).append((path, target))
        for size, files in by_size.items():
            for path, target in files:
                if len(files) == 1:
                    shutil.copy2(path, target)
                    continue
                with path.open('rb') as stream:
                    key = size, file_digest(stream, 'sha256').digest()
                if key in canonical:
                    os.link(canonical[key], target)
                    aliases[target.relative_to(output).as_posix()] = canonical[key].relative_to(output).as_posix()
                    saved_bytes += size
                else:
                    shutil.copy2(path, target)
                    canonical[key] = target
        output.rename(destination)
    return dict(aliases=aliases, duplicate_bytes_saved=saved_bytes, omitted_models=omitted)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path)
    parser.add_argument('--model-manifest', type=Path)
    args = parser.parse_args()
    print(json.dumps(stage(args.source.resolve(), args.destination.resolve(), args.model_manifest), indent=2))
