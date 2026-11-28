"""Assemble a local Lichii Xbox variant from built code and user-supplied artwork.

No downloads, no license grant for the supplied assets. See XBOX_ASSETS.md.
"""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base-zip', type=Path, required=True)
    parser.add_argument('--assets-root', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--verify-original', action='store_true')
    args = parser.parse_args()
    entries = json.loads(Path(__file__).with_name('xbox-assets.json').read_text())
    assets = {}
    for entry in entries:
        path = args.assets_root / entry['path']
        if not path.is_file():
            parser.error(f'missing local artwork: {path}; see XBOX_ASSETS.md')
        data = path.read_bytes()
        if not data.startswith(b'\x28\xb5\x2f\xfd'):
            parser.error(f'expected a zstd-compressed BNTX: {path}')
        if args.verify_original and hashlib.sha256(data).hexdigest() != entry['sha256']:
            parser.error(f'original artwork hash mismatch: {path}')
        assets[entry['path']] = data
    if args.output.exists() or args.output.resolve() == args.base_zip.resolve():
        parser.error('output must be a new file; existing packages are never overwritten')
    prefix = '0400486024DEC000/Hyrule Armory/'
    with zipfile.ZipFile(args.base_zip) as source:
        names = source.namelist()
        if prefix+'exefs/subsdk4' not in names:
            parser.error('base ZIP must be the built Lichii Hyrule Armory v1.1 package')
        readme = source.read(prefix+'README.txt').decode('utf-8-sig')
        if 'v1.1' not in readme:
            parser.error('base ZIP must describe v1.1')
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open('xb') as handle, zipfile.ZipFile(handle,'w',zipfile.ZIP_DEFLATED) as target:
            for info in source.infolist():
                if info.filename.startswith(prefix+'romfs/'):
                    continue
                data = source.read(info)
                if info.filename == prefix+'README.txt':
                    data = (readme.replace('PLAYSTATION','XBOX').replace('PlayStation','Xbox')+
                        '\nLOCAL REBUILD: supplied artwork is not covered by the source license.\n'
                        'Check the artwork license and credits before redistribution.\n').encode('utf-8')
                target.writestr(info,data)
            for rel,data in assets.items():
                info=zipfile.ZipInfo(prefix+'romfs/'+rel,(2026,11,28,0,0,0))
                info.compress_type=zipfile.ZIP_DEFLATED
                target.writestr(info,data)
    print(f'{args.output.name}  SHA-256 {hashlib.sha256(args.output.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
