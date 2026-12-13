"""Optional GPU placement for isolated interoperability fixtures."""
import json
import os
from pathlib import Path
import subprocess


def auto_placement():
    return os.environ.get("ALFRED_TEST_AUTO_PLACEMENT") == "1"


def configure_fixture(binary, directory, env, report):
    if not auto_placement():
        return
    config = json.loads(subprocess.check_output(
        [str(binary), "config", "show", "--data-dir", str(directory)], env=env, text=True))
    config["network"]["offline"] = True
    settings = dict(n_ctx=4096, load_profile="auto", n_gpu_layers=-1)
    config["resources"].update(settings)
    (Path(directory) / "server.json").write_text(json.dumps(config), encoding="utf8")
    report["placement"] = settings
