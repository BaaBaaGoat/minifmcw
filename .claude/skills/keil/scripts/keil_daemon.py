#!/usr/bin/env python3
"""Keil UVSOCK daemon — maintains a persistent debug session.

Reads JSON commands from CMD_FILE, executes them against Keil UVSOCK,
writes JSON results to RESULT_FILE.

Command format (one JSON object per file, daemon polls every 0.1 s):
  {"cmd": "status"}
  {"cmd": "enter_debug"}
  {"cmd": "exit_debug"}
  {"cmd": "start"}
  {"cmd": "stop"}
  {"cmd": "create_bp",  "symbol": "radar_laser_fusion"}
  {"cmd": "delete_bp",  "id": 1}
  {"cmd": "eval",       "expr":   "dist_filted"}
  {"cmd": "exec_cmd",   "text":   "p dist_filted"}
  {"cmd": "wait_break", "timeout": 30}
  {"cmd": "quit"}

Result format:
  {"ok": true,  "cmd": "...", "value": ..., "msg": "..."}
  {"ok": false, "cmd": "...", "error": "..."}

Usage
-----
  # Start daemon (launches Keil automatically):
  python keil_daemon.py

  # Start daemon, connect to already-running Keil:
  python keil_daemon.py --no-launch

  # Then issue commands via keil_cmd.py:
  python keil_cmd.py eval dist_filted
  python keil_cmd.py start
  python keil_cmd.py wait_break
"""

import argparse
import json
import os
import socket
import struct
import subprocess
import sys
import threading
import time

# ---------------------------------------------------------------------------
# Paths / config
# ---------------------------------------------------------------------------
HERE         = os.path.dirname(os.path.abspath(__file__))
CMD_FILE     = os.path.join(HERE, 'keil_cmd.json')
RESULT_FILE  = os.path.join(HERE, 'keil_result.json')
PID_FILE     = os.path.join(HERE, 'keil_daemon.pid')

UVSOCK_PORT  = 4828
KEIL_EXE     = r'C:\Keil_v5\UV4\UV4.exe'
PROJECT_PATH = r'F:\FMCW\MDK-ARM\FMCW.uvprojx'

# ---------------------------------------------------------------------------
# UVSOCK protocol
# ---------------------------------------------------------------------------
UV_GEN_GET_VERSION     = 0x0001
UV_DBG_ENTER           = 0x2000
UV_DBG_EXIT            = 0x2001
UV_DBG_START_EXECUTION = 0x2002
UV_DBG_STOP_EXECUTION  = 0x2003
UV_DBG_CALC_EXPRESSION = 0x200A
UV_DBG_CREATE_BP       = 0x2014
UV_DBG_EXEC_CMD        = 0x2020
UV_CMD_RESPONSE        = 0x3000
UV_ASYNC_MSG           = 0x4000
UV_DBG_CMD_OUTPUT      = 0x5020

UV_STATUS_SUCCESS   = 0
UV_STATUS_DEBUGGING = 10
UV_STATUS_BP_CREATED = 22

VTT_void   = 0
VTT_char   = 1
VTT_uchar  = 3   # uint8_t
VTT_int    = 4
VTT_uint   = 5
VTT_long   = 8
VTT_ulong  = 9
VTT_float  = 10
VTT_double = 11
VTT_int64  = 19
VTT_uint64 = 20

BRKTYPE_EXEC = 1

HEADER_FMT  = '<IIIQdI'
HEADER_SIZE = struct.calcsize(HEADER_FMT)   # 32


# ---------------------------------------------------------------------------
# UVSOCK session class
# ---------------------------------------------------------------------------

class KeilSession:
    def __init__(self, port: int = UVSOCK_PORT):
        self.port    = port
        self.sock    = None
        self._lock   = threading.Lock()
        self._async  = []   # pending async messages (thread-safe via _lock)
        self._reader = None
        self._running = False

    # ------------------------------------------------------------------
    # Connection
    # ------------------------------------------------------------------

    def connect(self):
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.connect(('127.0.0.1', self.port))
        self.sock = s
        self._running = True
        self._reader = threading.Thread(target=self._recv_loop, daemon=True)
        self._reader.start()

    def close(self):
        self._running = False
        if self.sock:
            try: self.sock.close()
            except: pass

    # ------------------------------------------------------------------
    # Background reader thread — demultiplexes async and sync messages
    # ------------------------------------------------------------------

    def _recv_loop(self):
        """Receive all messages from Keil in a background thread."""
        while self._running:
            try:
                self.sock.settimeout(1.0)
                hdr = self._recv_n(HEADER_SIZE)
                _, msg_cmd, buf_len, _, _, _ = struct.unpack(HEADER_FMT, hdr)
                payload = self._recv_n(buf_len) if buf_len else b''

                inner, status, tail = 0, 0, payload
                if msg_cmd in (UV_CMD_RESPONSE, UV_ASYNC_MSG) and len(payload) >= 8:
                    inner, status = struct.unpack('<II', payload[:8])
                    tail = payload[8:]

                with self._lock:
                    self._async.append((msg_cmd, inner, status, tail))

            except socket.timeout:
                continue
            except Exception:
                self._running = False
                break

    def _recv_n(self, n: int) -> bytes:
        buf = b''
        while len(buf) < n:
            chunk = self.sock.recv(n - len(buf))
            if not chunk:
                raise ConnectionError('Socket closed')
            buf += chunk
        return buf

    # ------------------------------------------------------------------
    # Synchronous drain: wait for a specific UV_CMD_RESPONSE
    # ------------------------------------------------------------------

    def _drain_for(self, cmd: int, timeout: float = 30.0):
        """Block until CMD_RESPONSE with inner_cmd == cmd arrives.
        Returns (status, tail).  Async messages are saved for wait_break().
        """
        deadline = time.time() + timeout
        debug_lines = []
        while time.time() < deadline:
            time.sleep(0.02)
            with self._lock:
                msgs = list(self._async)
                self._async.clear()

            for msg_cmd, inner, status, tail in msgs:
                if msg_cmd == UV_DBG_CMD_OUTPUT:
                    line = tail.decode('ascii', errors='replace').rstrip('\x00\r\n')
                    if line:
                        debug_lines.append(line)
                    continue
                if msg_cmd == UV_CMD_RESPONSE and inner == cmd:
                    return status, tail, debug_lines
                if msg_cmd == UV_ASYNC_MSG:
                    with self._lock:
                        self._async.append((msg_cmd, inner, status, tail))

        raise TimeoutError(f'No response for cmd {cmd:#06x}')

    # ------------------------------------------------------------------
    # Commands
    # ------------------------------------------------------------------

    def send(self, cmd: int, data: bytes = b''):
        pkt = struct.pack(HEADER_FMT,
                          HEADER_SIZE + len(data), cmd, len(data), 0, 0.0, 0) + data
        with self._lock:
            self.sock.sendall(pkt)

    def get_version(self):
        self.send(UV_GEN_GET_VERSION)
        st, tail, _ = self._drain_for(UV_GEN_GET_VERSION)
        return st, tail[:4].hex() if len(tail) >= 4 else ''

    def enter_debug(self):
        self.send(UV_DBG_ENTER)
        st, tail, dbg = self._drain_for(UV_DBG_ENTER, timeout=60)
        return st, dbg

    def exit_debug(self):
        self.send(UV_DBG_EXIT)
        try:
            st, _, _ = self._drain_for(UV_DBG_EXIT, timeout=10)
        except TimeoutError:
            st = -1
        return st

    def start(self):
        self.send(UV_DBG_START_EXECUTION)
        st, _, dbg = self._drain_for(UV_DBG_START_EXECUTION, timeout=10)
        return st, dbg

    def stop(self):
        self.send(UV_DBG_STOP_EXECUTION)
        st, _, dbg = self._drain_for(UV_DBG_STOP_EXECUTION, timeout=10)
        return st, dbg

    def create_bp(self, symbol: str):
        sym = symbol.encode('ascii') + b'\x00'
        data = struct.pack('<IIIII', BRKTYPE_EXEC, 1, 0, len(sym), 1) + sym + b'\x00'
        self.send(UV_DBG_CREATE_BP, data)
        st, tail, dbg = self._drain_for(UV_DBG_CREATE_BP, timeout=60)
        return st, dbg

    def eval_expr(self, expr: str):
        """Evaluate a C expression, return (vtype, python_value, string_repr)."""
        expr_b = expr.encode('ascii') + b'\x00'
        tval   = struct.pack('<I8s', VTT_void, b'\x00' * 8)
        sstr   = struct.pack('<I', len(expr_b)) + expr_b
        self.send(UV_DBG_CALC_EXPRESSION, tval + sstr)
        st, tail, _ = self._drain_for(UV_DBG_CALC_EXPRESSION, timeout=5)
        if st != UV_STATUS_SUCCESS:
            return None, None, f'FAILED status={st}'
        vtype, val = self._parse_tval(tail)
        # Try to also get string form from SSTR part of response
        sval = ''
        if len(tail) >= 16:
            nlen = struct.unpack('<I', tail[12:16])[0]
            raw  = tail[16:16 + nlen]
            sval = raw.decode('ascii', errors='replace').rstrip('\x00')
        return vtype, val, sval

    def exec_cmd(self, cmd_text: str):
        """Send a Keil debugger command string (like typing in the cmd window)."""
        cmd_b = cmd_text.encode('ascii') + b'\x00'
        nlen  = len(cmd_b)
        data  = (struct.pack('<I', 0) +          # bEcho=0 (UINT with bitfield)
                 b'\x00' * 28 +                  # nRes[7]
                 struct.pack('<I', nlen) +        # sCmd.nLen
                 cmd_b + b'\x00' * (256 - nlen)) # sCmd.szStr padded
        self.send(UV_DBG_EXEC_CMD, data)
        st, _, dbg = self._drain_for(UV_DBG_EXEC_CMD, timeout=10)
        return st, dbg

    def wait_break(self, timeout: float = 60.0):
        """Block until UV_ASYNC_MSG / UV_DBG_STOP_EXECUTION (breakpoint hit)."""
        deadline = time.time() + timeout
        debug_lines = []
        while time.time() < deadline:
            time.sleep(0.05)
            with self._lock:
                msgs = list(self._async)
                self._async.clear()

            for msg_cmd, inner, status, tail in msgs:
                if msg_cmd == UV_DBG_CMD_OUTPUT:
                    line = tail.decode('ascii', errors='replace').rstrip('\x00\r\n')
                    if line:
                        debug_lines.append(line)
                    continue
                if msg_cmd == UV_ASYNC_MSG and inner == UV_DBG_STOP_EXECUTION:
                    return status, debug_lines
                # Stash back anything else
                with self._lock:
                    self._async.append((msg_cmd, inner, status, tail))

        raise TimeoutError('wait_break timed out')

    @staticmethod
    def _parse_tval(data: bytes):
        if len(data) < 12:
            return VTT_void, None
        vtype, = struct.unpack('<I', data[:4])
        raw8   = data[4:12]
        if   vtype == VTT_float:  return vtype, struct.unpack('<f', raw8[:4])[0]
        elif vtype == VTT_double: return vtype, struct.unpack('<d', raw8)[0]
        elif vtype in (VTT_int,   VTT_long):  return vtype, struct.unpack('<i', raw8[:4])[0]
        elif vtype in (VTT_uint,  VTT_ulong): return vtype, struct.unpack('<I', raw8[:4])[0]
        elif vtype in (VTT_char,  VTT_uchar): return vtype, raw8[0]
        elif vtype == VTT_int64:  return vtype, struct.unpack('<q', raw8)[0]
        elif vtype == VTT_uint64: return vtype, struct.unpack('<Q', raw8)[0]
        else:                     return vtype, int.from_bytes(raw8[:4], 'little')


# ---------------------------------------------------------------------------
# Daemon main loop
# ---------------------------------------------------------------------------

def _write_result(result: dict):
    tmp = RESULT_FILE + '.tmp'
    with open(tmp, 'w') as f:
        json.dump(result, f, indent=2)
    os.replace(tmp, RESULT_FILE)


def _handle_command(sess: KeilSession, req: dict) -> dict:
    cmd = req.get('cmd', '')
    try:
        if cmd == 'status':
            st, ver = sess.get_version()
            return {'ok': True, 'cmd': cmd, 'status': st, 'version': ver}

        elif cmd == 'enter_debug':
            st, dbg = sess.enter_debug()
            return {'ok': True, 'cmd': cmd, 'status': st, 'debug': dbg}

        elif cmd == 'exit_debug':
            st = sess.exit_debug()
            return {'ok': True, 'cmd': cmd, 'status': st}

        elif cmd == 'start':
            st, dbg = sess.start()
            return {'ok': True, 'cmd': cmd, 'status': st, 'debug': dbg}

        elif cmd == 'stop':
            st, dbg = sess.stop()
            return {'ok': True, 'cmd': cmd, 'status': st, 'debug': dbg}

        elif cmd == 'create_bp':
            symbol = req.get('symbol', 'radar_laser_fusion')
            st, dbg = sess.create_bp(symbol)
            return {'ok': True, 'cmd': cmd, 'status': st, 'symbol': symbol, 'debug': dbg}

        elif cmd == 'eval':
            expr = req['expr']
            vtype, val, sval = sess.eval_expr(expr)
            return {'ok': True, 'cmd': cmd, 'expr': expr,
                    'vtype': vtype, 'value': val, 'string': sval}

        elif cmd == 'exec_cmd':
            text = req['text']
            st, dbg = sess.exec_cmd(text)
            return {'ok': True, 'cmd': cmd, 'status': st, 'debug': dbg}

        elif cmd == 'wait_break':
            timeout = float(req.get('timeout', 60))
            st, dbg = sess.wait_break(timeout)
            return {'ok': True, 'cmd': cmd, 'stop_status': st, 'debug': dbg}

        elif cmd == 'quit':
            return {'ok': True, 'cmd': cmd, 'msg': 'quitting'}

        else:
            return {'ok': False, 'cmd': cmd, 'error': f'Unknown command: {cmd}'}

    except Exception as e:
        return {'ok': False, 'cmd': cmd, 'error': str(e)}


def run_daemon(sess: KeilSession):
    print(f'Daemon ready. CMD_FILE: {CMD_FILE}', flush=True)
    print(f'               RESULT:   {RESULT_FILE}', flush=True)

    # Write initial status
    try:
        st, ver = sess.get_version()
        _write_result({'ok': True, 'cmd': 'ready', 'version': ver})
        print(f'Connected to Keil UVSOCK, version={ver}', flush=True)
    except Exception as e:
        _write_result({'ok': False, 'cmd': 'ready', 'error': str(e)})
        print(f'WARNING: get_version failed: {e}', flush=True)

    last_mtime = 0
    while True:
        try:
            mtime = os.path.getmtime(CMD_FILE) if os.path.exists(CMD_FILE) else 0
        except OSError:
            mtime = 0

        if mtime > last_mtime:
            last_mtime = mtime
            try:
                with open(CMD_FILE) as f:
                    req = json.load(f)
                print(f'CMD: {req}', flush=True)
                result = _handle_command(sess, req)
                _write_result(result)
                print(f'RST: {result}', flush=True)
                if req.get('cmd') == 'quit':
                    break
            except Exception as e:
                _write_result({'ok': False, 'cmd': '?', 'error': str(e)})

        time.sleep(0.1)


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--no-launch', action='store_true',
                    help='Do not start Keil; connect to already-running instance')
    ap.add_argument('--port', type=int, default=UVSOCK_PORT)
    args = ap.parse_args()

    if not args.no_launch:
        print(f'Launching Keil: {KEIL_EXE}', flush=True)
        subprocess.Popen([KEIL_EXE, PROJECT_PATH, f'-s{args.port}'])
        print('Waiting 12 s for Keil to initialise...', flush=True)
        time.sleep(12)

    print(f'Connecting to localhost:{args.port} ...', flush=True)
    sess = KeilSession(args.port)
    for attempt in range(12):
        try:
            sess.connect()
            break
        except (ConnectionRefusedError, OSError):
            if attempt == 11:
                print('ERROR: Cannot connect.', flush=True)
                sys.exit(1)
            time.sleep(2)

    # Write PID
    with open(PID_FILE, 'w') as f:
        f.write(str(os.getpid()))

    try:
        run_daemon(sess)
    finally:
        sess.close()
        if os.path.exists(PID_FILE):
            os.remove(PID_FILE)
        print('Daemon stopped.', flush=True)


if __name__ == '__main__':
    main()
