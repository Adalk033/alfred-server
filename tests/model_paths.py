"""Locate existing weights for opt-in integration tests; never create/copy them."""
import os
from pathlib import Path


def existing_models_dir():
    if os.environ.get('ALFRED_TEST_MODEL_DIR'):
        return Path(os.environ['ALFRED_TEST_MODEL_DIR'])
    current = Path(os.environ['LOCALAPPDATA']) / 'AlfredServer' / 'models'
    if all((current / name).is_file() for name in
           ('Inkling-2-Mini-UD-IQ1_S.gguf', 'Qwen3.5-9B-Q5_K_M.gguf')):
        return current
    return Path(os.environ['APPDATA']) / 'Alfred' / 'models'
