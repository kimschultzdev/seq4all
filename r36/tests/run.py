#!/usr/bin/env python3
"""make test: every suite, against the test build. usage: tests/run.py <binary>"""
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
bad = [n for n in ("test_buttons.py", "test_engines.py", "test_settings.py", "test_touch.py") if subprocess.run([sys.executable, here / n, *sys.argv[1:]]).returncode]
sys.exit(f"failed: {', '.join(bad)}" if bad else 0)
