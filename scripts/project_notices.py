"""Project notices distributed with the hosts and their relink materials."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROJECT_NOTICES = {name: ROOT / name for name in ('LICENSE', 'NOTICE.md', 'THIRD_PARTY_NOTICES.md')}
SHARED_APK_NOTICES = {
    'assets/licenses/WA2-Shared-Recomp-LICENSE.txt': PROJECT_NOTICES['LICENSE'],
    'assets/licenses/WA2-Shared-Recomp-NOTICE.md': PROJECT_NOTICES['NOTICE.md'],
    'assets/licenses/THIRD_PARTY_NOTICES.md': PROJECT_NOTICES['THIRD_PARTY_NOTICES.md'],
}


def verify_shared_apk_notices(archive):
    for name, path in SHARED_APK_NOTICES.items():
        if name not in archive.namelist() or archive.read(name) != path.read_bytes():
            raise ValueError(f'APK project notice missing or stale: {name}. Repackage the APK first.')
