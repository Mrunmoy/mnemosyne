#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Check exact nonreturning-policy outcomes without treating arbitrary failure as success."""
import resource
import signal
import subprocess
import sys
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
for argument,expected in [('failure',73),('returning',-signal.SIGABRT)]:
    result=subprocess.run([sys.argv[1],argument],timeout=10)
    if result.returncode!=expected:
        raise SystemExit(f'{argument}: expected exit {expected}, got {result.returncode}')
print('PASS fatal policy and returning-handler abort fallback')
