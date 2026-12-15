"""PlatformIO pre-build hook: never require a separate filesystem upload."""
Import('env')
import subprocess
import sys
from pathlib import Path

root = Path(env.subst('$PROJECT_DIR'))
subprocess.run([sys.executable, str(root/'tools/embed_web.py')], cwd=root, check=True)
env.Append(CPPPATH=[str(root/'.pio/generated')])
