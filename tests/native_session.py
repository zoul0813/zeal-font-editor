"""Synchronous JSONL driver for the native UI smoke tests."""
import json
import subprocess


class NativeSession:
    def __init__(self, root, directory, rom, tf):
        self.proc = subprocess.Popen([
            'zeal-headless', '--isolated', '--rtc-start', '946684800', '--console',
            '--strict', '--format=jsonl', '--rom', str(rom), '--tf', str(tf),
            '--map', str(root/'bin/zfont.map')], cwd=directory, text=True,
            stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.retries = 0

    def __enter__(self):
        return self

    def __exit__(self, typ, value, trace):
        self.proc.stdin.close()
        self.proc.stdout.close()
        try:
            code = self.proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
            raise
        if not typ and code:
            raise RuntimeError(f'emulator exited {code}')

    def do(self, command):
        self.proc.stdin.write(command+'\n')
        self.proc.stdin.flush()
        line = self.proc.stdout.readline()
        if not line:
            raise RuntimeError(f'no response: {command}')
        row = json.loads(line)
        if not row['ok']:
            raise RuntimeError((command, row))
        return row['data']

    def boot(self, executable='ZFONT.BIN'):
        self.do('run 20000000')
        for c in executable:
            if c == ':':
                for command in ('press SHIFT', 'run 350000', 'tap SEMICOLON', 'run 350000',
                                'release SHIFT', 'run 350000'):
                    self.do(command)
            else:
                key = {'.': 'PERIOD', '/': 'SLASH'}.get(c, c)
                self.do('tap ' + key)
                self.do('run 650000')
        self.do('tap ENTER')
        self.do('run 650000')
        self.ready(100_000_000)

    def ready(self, limit=40_000_000):
        return self.do(f'until _editor_poll {limit}')

    def byte(self, name):
        return self.do(f'rb {name} 1')['bytes'][0]

    def key(self, key, address, expected, previous=None, limit=75_000_000):
        # The emulator/ROM pair occasionally misses a scripted key. Only
        # resend after checking that the previous state is unchanged, and
        # vary its timing relative to the poll. Do not paper over wrong states.
        before = self.byte(address)
        if previous is not None:
            assert before == previous, (key, address, before, previous)
        assert before != expected, (key, address, expected)
        for n in range(4):
            self.do(f'run {650000 + n * 97331}')
            self.do(f'press {key}')
            self.do('run 70000')
            self.do(f'release {key}')
            self.do('run 300000')  # Let the PS/2 break-code sequence finish.
            self.ready(limit)
            got = self.byte(address)
            if got == expected:
                return
            assert got == before, (key, address, got, expected)
            self.retries += 1
        raise AssertionError((key, address, got, expected, 'no transition after four held inputs'))
