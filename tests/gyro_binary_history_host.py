#!/usr/bin/env python3
"""Generate isolated binary-search candidates from the pinned real headers and run A/B."""
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HEADERS = {
    'clone_gyro_history.hpp': 'd9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6',
    'clone_thermal_gyro_history.hpp': '4d0acc247dcfe5534f0d843dc36d9ee81bbca1c2',
}
OLD = 'for(unsigned i=1;i<count_&&reached<end;++i){'
NEW = '''// First right endpoint strictly greater than start (upper_bound).
        unsigned first=1, last=count_;
        if(start<end && start!=at(0).t){
            while(first<last){
                const unsigned mid=first+(last-first)/2;
                if(at(mid).t<=start)first=mid+1;else last=mid;
            }
        }
        for(unsigned i=first;i<count_&&reached<end;++i){'''


def main():
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)
        for name, expected in HEADERS.items():
            raw = (ROOT / 'include' / name).read_bytes()
            sha = hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()
            if sha != expected:
                raise RuntimeError(f'{name}: baseline changed ({sha}); review before regenerating')
            source = raw.decode()
            assert source.count(OLD) == 1
            source = source.replace(OLD, NEW).replace('namespace ase', 'namespace ase_binary')
            (tmp / ('binary_'+name)).write_text(source)
        for flags in [ ['-O2'], ['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] ]:
            exe = tmp / 'test'
            subprocess.run([os.environ.get('CXX','g++'),'-std=c++11','-Wall','-Wextra','-Werror',*flags,
                            '-I'+str(ROOT/'include'),'-I'+str(tmp),str(ROOT/'tests/gyro_binary_history_host.cpp'),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)

if __name__ == '__main__':
    main()
