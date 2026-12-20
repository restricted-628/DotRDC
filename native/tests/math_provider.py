"""Use the selected SH4ZAM software backend in application host tests."""
import os
from pathlib import Path

def math_sdk():
    root = Path(__file__).resolve().parents[2]
    sdk = os.environ.get('SH4ZAM_SDK') or os.environ.get('KOS_BASE')
    return Path(sdk or root / 'work/KOS-Experimental-master-20261114').resolve()

def host_math_flags():
    sdk = math_sdk()
    headers = Path(os.environ.get('SH4ZAM_HEADERS', sdk / 'addons/libsh4zam/upstream/include'))
    if headers.resolve() != sdk / 'addons/libsh4zam/upstream/include':
        raise ValueError('Select SH4ZAM_SDK so host headers and software sources stay together')
    if not (headers / 'sh4zam/shz_scalar.h').is_file():
        raise FileNotFoundError(f'SH4ZAM headers missing: {headers}')
    return ['-isystem', str(headers)]
