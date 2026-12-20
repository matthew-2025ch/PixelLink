#!/usr/bin/env python3
"""Fetch pinned public NES accuracy fixtures into ignored build data.

No commercial ROMs are downloaded. This script never edits the game library,
never runs during CMake configuration/build, and does not replace mismatched
existing files. Upstream readmes are preserved with a deterministic manifest.
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import sys
from urllib.request import Request, urlopen


REPOSITORY = "https://github.com/christopherpow/nes-test-roms"
REVISION = "95d8f621ae55cee0d09b91519a8989ae0e64753b"
BASE_URL = f"https://raw.githubusercontent.com/christopherpow/nes-test-roms/{REVISION}"
PROJECT = Path(__file__).resolve().parent.parent
MAX_DOWNLOAD_BYTES = 2 * 1024 * 1024
FILES = {
    'instr_test-v5/rom_singles/01-basics.nes': '4dd1cdd406bc3f747972e7da314ce8ca89321eb7a836c1ced569ee54ae44a384',
    'instr_test-v5/rom_singles/02-implied.nes': '1c4d4fa130cf6feebc072543a5cd3627ae71063b56b08642bf43e9a6c6f44996',
    'instr_test-v5/rom_singles/03-immediate.nes': '6f7ad8ff31c762c37deaee0f323df03eb94025cf1f3b0343ebe6fe567da0e943',
    'instr_test-v5/rom_singles/04-zero_page.nes': '7a8feada4bb4460250c8f05401e5d728878bbe71956756d0b11d488e57eb12fd',
    'instr_test-v5/rom_singles/05-zp_xy.nes': '767f422dc4e651e331456b207f7c6d60d19329fde0c0827e83591dbd91ae5e23',
    'instr_test-v5/rom_singles/06-absolute.nes': '98df36dc4fcc4f37d9eb0539c71283020776b1e5dc6a6ce58671739a8d6534af',
    'instr_test-v5/rom_singles/07-abs_xy.nes': '9ff58d77d8d384cc918fcd3ed877898c5e7330cd475ed2dafb11cbe80ff32eff',
    'instr_test-v5/rom_singles/08-ind_x.nes': '2ec6f5d4a8caee5d8295cebe563f203c26ea9bc05f1dbc967feb88f5dc4f261f',
    'instr_test-v5/rom_singles/09-ind_y.nes': '0fbc8b228d5daa83a4a083bf87ae3a61b5247ebdd91a6b91c8cf8c42784804ac',
    'instr_test-v5/rom_singles/10-branches.nes': '63ab768e88931db6f7dfcfafe43d5e29ebc3dcb80da8fc7fcda8c930f34aef54',
    'instr_test-v5/rom_singles/11-stack.nes': 'c534191fe3ea4c8940944fda98dd58eb42710268d453f97e8e2c4ae7f15f9cdb',
    'instr_test-v5/rom_singles/12-jmp_jsr.nes': 'f5b4652690fc04e6b573a2b3b54a29407ad0615d3c264e7cb618b6694b50de55',
    'instr_test-v5/rom_singles/13-rts.nes': 'b711d25bc55585c252046a1304a0bc64c13cacce7c96a1bac5c8e91f9fc2597f',
    'instr_test-v5/rom_singles/14-rti.nes': 'f084b00605be1840946b53935032581e68abe1bb24479942751cfe46ddfcb280',
    'instr_test-v5/rom_singles/15-brk.nes': 'da7ae9a191c4483b540771e15b1f6f18df68f1d1ecd717b59ea8b1ee3596ec3e',
    'instr_test-v5/rom_singles/16-special.nes': '7d03410b61784e49920901e84b00a4f31a19078391f20005c6fac9036d2190f7',
    'instr_test-v5/readme.txt': 'a4e96a8896f97d2b95edce9b5c16993cd04db00e14f48e37b888d1d92c102ebd',
    'instr_timing/rom_singles/1-instr_timing.nes': 'e260068839fe3d0402376e97e4ee15f5790ee77c701fd0700bba057527910222',
    'instr_timing/rom_singles/2-branch_timing.nes': '0afaa393f375844ab98834c1ecba7fa6d8c44880c8b6e738936d0f04a84c8538',
    'instr_timing/readme.txt': 'bffabad665efc2549cab5ed2733506593f3a4aa8d43d90eea374bb55d7c47d5a',
    'ppu_vbl_nmi/rom_singles/01-vbl_basics.nes': '06aea5af4edab4e3141c939cd5ac9936f8758203b25dcaf84ae1a09db49e024a',
    'ppu_vbl_nmi/rom_singles/02-vbl_set_time.nes': 'dd98856130078844e3aa4bd95a9be8ab501ea84c089f1d8ad49a1b20af4b3a80',
    'ppu_vbl_nmi/rom_singles/03-vbl_clear_time.nes': '787fdaa4dd6c5b6df5f4308fb6d55b57e2c2f69bd5ecdf8ad5c69735db4fcc72',
    'ppu_vbl_nmi/rom_singles/04-nmi_control.nes': '84722c75b896c47c8642f83220230fe14f0a31e55e26ecb83c400e6a26d91b32',
    'ppu_vbl_nmi/rom_singles/05-nmi_timing.nes': '72e515d689d7404ae5779b8c9c4c7b3563a755a94bd44864516f1b03df044482',
    'ppu_vbl_nmi/rom_singles/06-suppression.nes': '811dd5997bbf48c2e5687ab06845f17ea76b2be472786596c334137582cc72aa',
    'ppu_vbl_nmi/rom_singles/07-nmi_on_timing.nes': '1ed154363660b5775b112ae63ce9bb4e400ebde2afef4d0ac12fc433efda3702',
    'ppu_vbl_nmi/rom_singles/08-nmi_off_timing.nes': '1d2a4093091c8e58a7f99d6a3531bbc6346b52cfc59bcb17ca04c1f2376cf2fc',
    'ppu_vbl_nmi/rom_singles/09-even_odd_frames.nes': '1ac04283021ddd9294cc74ee709c55e20a350dc4815c15a8a93b3654837e858d',
    'ppu_vbl_nmi/rom_singles/10-even_odd_timing.nes': '7217d2d172ce11ad45c4da40c2f22201cf0eb758bc2cd8dd39d2cf0a7d4ca83e',
    'ppu_vbl_nmi/readme.txt': '3f6f7095cc2868b3dae63b0c36ccbaddfe0496aa3585a3f0189674748aa6dd2c',
    'apu_test/rom_singles/1-len_ctr.nes': 'aacf86c1d773badd11392e54506a43a06a3dd0b67a4c255909d1daf770a4a1e2',
    'apu_test/rom_singles/2-len_table.nes': 'c002ff1483b4dfb36a6eb004d49739cd58a2dff16e0bac167d5a7c12235caeeb',
    'apu_test/rom_singles/3-irq_flag.nes': 'dd888551665937391a2d691b1f96d1858316dbfce4951306146e9e396367f079',
    'apu_test/rom_singles/4-jitter.nes': 'bff573d72d0f134fe307f0bb8b968b8d2ffdb85e8aadad9c152839068d6db32a',
    'apu_test/rom_singles/5-len_timing.nes': '4d88f8cc0b21303dc151af4d0f4169d79284634a73082d7ea1ae5cfafedd1e46',
    'apu_test/rom_singles/6-irq_flag_timing.nes': 'fc1daff82dd1a49c7c1242392ffbf1c6f44fb70156868582117f2a844cc4dffd',
    'apu_test/rom_singles/7-dmc_basics.nes': '547324867ee0ba2aa11401001d8d1288530aa4e0ecaaac1667ce79980a388ec1',
    'apu_test/rom_singles/8-dmc_rates.nes': '5d9a79a505b37fa277cacc95a362f7e2a56e59ace7a698213d78432cc06a8867',
    'apu_test/readme.txt': 'ee5bb50953f2d7f849ef58dc25a5a099f3ee952b59d1a2d8972418d49af7e14b',
}


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check_file(target: Path, expected: str) -> bool:
    if not target.exists():
        return False
    if not target.is_file() or digest(target.read_bytes()) != expected:
        raise RuntimeError(f"Existing file has unexpected contents; leaving it unchanged: {target}")
    return True


def write_new(target: Path, data: bytes) -> None:
    target.parent.mkdir(parents=True, exist_ok=True)
    created = False
    try:
        with target.open("xb") as output:
            created = True
            output.write(data)
    except FileExistsError:
        if not check_file(target, digest(data)):
            raise
    except BaseException:
        # Only remove the incomplete file this call just created.
        if created:
            target.unlink(missing_ok=True)
        raise


def acquire(destination: Path, name: str, expected: str, verify_only: bool) -> None:
    target = destination / name
    if check_file(target, expected):
        return
    if verify_only:
        raise RuntimeError(f"Missing fixture: {target}")
    request = Request(f"{BASE_URL}/{name}", headers={"User-Agent": "PixelLink-NES-test-fixtures/1"})
    with urlopen(request, timeout=45) as response:
        data = response.read(MAX_DOWNLOAD_BYTES + 1)
    if len(data) > MAX_DOWNLOAD_BYTES:
        raise RuntimeError(f"Download exceeds fixture size limit: {name}")
    if digest(data) != expected:
        raise RuntimeError(f"SHA-256 mismatch for {name}; download was not saved")
    write_new(target, data)


def manifest() -> bytes:
    records = [{"path": name, "url": f"{BASE_URL}/{name}", "sha256": value} for name, value in FILES.items()]
    value = {
        "schema": 1,
        "repository": REPOSITORY,
        "revision": REVISION,
        "authors": ["Shay Green (blargg); see each suite's readme.txt"],
        "rom_count": sum(name.endswith(".nes") for name in FILES),
        "files": records,
    }
    return (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=PROJECT / "out/nes-test-roms",
                        help="Destination below this repository's out/ directory")
    parser.add_argument("--verify-only", action="store_true", help="Check existing fixtures without downloading or writing")
    args = parser.parse_args()
    destination = args.directory.resolve()
    try:
        destination.relative_to((PROJECT / "out").resolve())
    except ValueError:
        parser.error("--directory must stay inside this repository's ignored out/ directory")
    try:
        with ThreadPoolExecutor(max_workers=4) as executor:
            futures = [executor.submit(acquire, destination, name, value, args.verify_only) for name, value in FILES.items()]
            for future in futures:
                future.result()
        data = manifest()
        target = destination / "manifest.json"
        if args.verify_only:
            if not check_file(target, digest(data)):
                raise RuntimeError(f"Missing provenance manifest: {target}")
        else:
            write_new(target, data)
    except Exception as error:
        print(f"NES fixture acquisition failed: {error}", file=sys.stderr)
        return 1
    print(f"Verified 36 NES test ROMs and 4 upstream readmes at {destination}")
    print(f"Source revision: {REVISION}")
    print(f"Manifest: {destination / 'manifest.json'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
