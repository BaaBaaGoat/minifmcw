#!/usr/bin/env python3
"""Send a single command to the running keil_daemon and print the result.

Usage
-----
  python keil_cmd.py status
  python keil_cmd.py enter_debug
  python keil_cmd.py start
  python keil_cmd.py stop
  python keil_cmd.py wait_break [timeout_secs]
  python keil_cmd.py create_bp [symbol]
  python keil_cmd.py eval <expression>
  python keil_cmd.py exec_cmd <keil_cmd_text>
  python keil_cmd.py exit_debug
  python keil_cmd.py quit
"""

import json
import os
import sys
import time

HERE        = os.path.dirname(os.path.abspath(__file__))
CMD_FILE    = os.path.join(HERE, 'keil_cmd.json')
RESULT_FILE = os.path.join(HERE, 'keil_result.json')


def send(req: dict, wait_secs: float = 15.0) -> dict:
    # Record result mtime before writing command so we can detect new result
    old_mtime = os.path.getmtime(RESULT_FILE) if os.path.exists(RESULT_FILE) else 0

    tmp = CMD_FILE + '.tmp'
    with open(tmp, 'w') as f:
        json.dump(req, f)
    os.replace(tmp, CMD_FILE)

    deadline = time.time() + wait_secs
    while time.time() < deadline:
        time.sleep(0.1)
        try:
            mtime = os.path.getmtime(RESULT_FILE)
        except OSError:
            continue
        if mtime > old_mtime:
            with open(RESULT_FILE) as f:
                return json.load(f)

    return {'ok': False, 'cmd': req.get('cmd'), 'error': 'Timeout waiting for daemon response'}


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        sys.exit(1)

    cmd = args[0]
    req = {'cmd': cmd}

    if cmd == 'eval' and len(args) >= 2:
        req['expr'] = ' '.join(args[1:])

    elif cmd == 'exec_cmd' and len(args) >= 2:
        req['text'] = ' '.join(args[1:])

    elif cmd == 'create_bp' and len(args) >= 2:
        req['symbol'] = args[1]

    elif cmd == 'wait_break' and len(args) >= 2:
        req['timeout'] = float(args[1])

    # Use a longer client-side wait for operations that can take a while
    wait = float(req.get('timeout', 15)) + 5 if cmd == 'wait_break' else 70.0

    result = send(req, wait_secs=wait)

    # Pretty-print
    print(json.dumps(result, indent=2))

    if not result.get('ok'):
        sys.exit(1)


if __name__ == '__main__':
    main()
