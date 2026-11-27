import hashlib
from pathlib import Path

import pytest

from tools.pe import MACHINE_I386, pe_exports, pe_machine, sha256_file

SYS_D3D8 = Path(r"C:\Windows\SysWOW64\d3d8.dll")


def test_sha256_file(tmp_path):
    p = tmp_path / "a.bin"
    p.write_bytes(b"pickup")
    assert sha256_file(p) == hashlib.sha256(b"pickup").hexdigest()


def test_rejects_non_pe(tmp_path):
    p = tmp_path / "x.dll"
    p.write_bytes(b"nao e um arquivo PE" * 10)
    with pytest.raises(ValueError):
        pe_machine(p)


@pytest.mark.skipif(not SYS_D3D8.exists(), reason="precisa do Windows 64 bits")
def test_reads_system_d3d8():
    assert pe_machine(SYS_D3D8) == MACHINE_I386
    assert "Direct3DCreate8" in pe_exports(SYS_D3D8)
