#!/usr/bin/env python3
"""What of this repository is OpenCore's, to be published, and what is the kernel's, to be kept: one list, checked.

  tools/opencore-public.py list            the files of the public tree (what OpenCore and its tools read)
  tools/opencore-public.py check           the split holds: no kernel source in the public tree, and every part
                                           the release kit takes (tools/opencore-kit.py) is in it
  tools/opencore-public.py export DIR      the public tree written into DIR (new or empty); nothing is sent anywhere

The public tree is OpenCore (boot/opencore), the tools it runs, the device manifests, the loader (arch/arm64/boot),
the licences and what changes Apple's xnu: the kernel's patches and overlay and the directories kernel/lib.sh
(OVERLAY_PLACES) puts into its tree. The release kit carries that kernel built (prebuilt/kernel), and the Apple Public
Source License asks for the source of a modified xnu that is handed on, so the source of the modifications is published
with it (NOTICE.md says the same). The Arcturus Engine (graphics/arcturus, MIT, our own code with Mesa's Adreno numbers
credited in its NOTICE) is published too, so that whoever has another Adreno can adapt it. What is not Apple's xnu and
not the engine stays private: the user space, the components, the drivers that are not in the overlay places. Whatever
PUBLIC does not name is private: a new directory stays out until it is named here.
"""
import ast
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import files  # noqa: E402  (the repository's files: git's list, or a release's)

ROOT = Path(__file__).resolve().parents[1]

# what modifies Apple's xnu (APSL-2.0): the patches, the overlay, which release it is made from, and the places
# kernel/lib.sh (OVERLAY_PLACES) puts into the tree; check() holds this list to that one
APSL = (
    'kernel/patches',
    'kernel/overlay',
    'kernel/UPSTREAM',
    'arch/arm64/kernel',
    'arch/arm64/include',
    'arch/arm64/configs',
    'crypto',
    'fs',
    'security',
    'drivers/board',
    'drivers/iokit',
    'include/board',
    'include/external',
)

# the GPU engine: our own code under the MIT licence (graphics/arcturus/LICENSE, NOTICE); it takes nothing of the kernel
ENGINE = (
    'graphics/arcturus',
)

# what is published: directories with everything under them, and single files
PUBLIC = (
    'boot/opencore',
    'tools',
    'device',
    'arch/arm64/boot',
    'LICENSES',
    'NOTICE.md',
    # what the loader's and the kernel's build scripts read
    'Kconfig',
    'arch/arm64/Kconfig',
    'drivers/Kconfig',
    'build.config.arm64',
    'build.config.arm64.llvm',
    'build.config.bench',
    'build.config.common',
    'build.config.darwin27',
    'build.config.loader',
    'build.config.qemu',
    'build.config.release',
    # the two files of the kernel's tree that the board tool and the kit's loader build read; nothing else of it
    'drivers/board/board.h',
    'kernel/host/llvm/place-kernel.py',
    *APSL,
    *ENGINE,
)

# inside PUBLIC, kept back: nothing now (the kernel's build configuration is part of what is published)
HELD_BACK = ()

# what is not published: the rest of the kernel's repository and the user space on top of it. The single files and
# the directories named in PUBLIC above are the exceptions.
KERNEL = ('kernel', 'drivers', 'userland', 'darwin', 'components', 'graphics', 'include')


def under(name, places):
    return any(name == p or name.startswith(p + '/') for p in places)


def tracked():
    return files.listed()


def public(names):
    return [n for n in names if under(n, PUBLIC) and not under(n, HELD_BACK)]


def kit_parts():
    """PARTS of tools/opencore-kit.py, read as the literal it is (the kit's own imports are not needed for this)."""
    tree = ast.parse((ROOT / 'tools/opencore-kit.py').read_text())
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(getattr(t, 'id', '') == 'PARTS' for t in node.targets):
            return ast.literal_eval(node.value)
    raise SystemExit('opencore-public: PARTS not found in tools/opencore-kit.py')


def check():
    names = tracked()
    inside = public(names)
    problems = []
    for name in inside:
        if under(name, KERNEL) and name not in PUBLIC and not under(name, APSL) and not under(name, ENGINE):
            problems.append(f'kernel source in the public tree: {name}')
    lib = (ROOT / 'kernel/lib.sh').read_text()
    block = lib.split('OVERLAY_PLACES=(', 1)[1].split(')', 1)[0]
    for place in (line.strip().strip('"').split(':')[0] for line in block.splitlines() if ':' in line):
        if not under(place, APSL):
            problems.append(f'kernel/lib.sh puts {place} into the tree, which is not in APSL here')
    kit = ast.parse((ROOT / 'tools/opencore-kit.py').read_text())
    for node in kit.body:
        if isinstance(node, ast.Assign) and any(getattr(t, 'id', '') == 'HELD_BACK' for t in node.targets):
            if tuple(ast.literal_eval(node.value)) != HELD_BACK:
                problems.append('tools/opencore-kit.py HELD_BACK is not the same as the one here')
    for part in kit_parts():
        if not under(part, PUBLIC) and not any(under(n, [part]) for n in inside):
            problems.append(f'the release kit takes {part}, which the public tree does not have')
        elif not any(under(n, [part]) for n in inside):
            problems.append(f'the release kit takes {part}, which is not tracked here')
    for problem in problems:
        print(problem)
    private = len(names) - len(inside)
    print(f'{len(inside)} files public, {private} kept private' + (': ok' if not problems else ''))
    return 1 if problems else 0


def export(directory):
    target = Path(directory)
    if target.exists() and any(target.iterdir()):
        print(f'opencore-public: {target} is not empty', file=sys.stderr)
        return 1
    if check():
        print('opencore-public: the split does not hold, nothing written', file=sys.stderr)
        return 1
    names = public(tracked())
    for name in names:
        source = ROOT / name
        if not source.is_file():
            continue
        destination = target / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination, follow_symlinks=False)
    # the repository's front page is written from this document (it is kept under boot/opencore/Docs/ so that it is checked)
    shutil.copy2(ROOT / 'boot/opencore/Docs/Repository.md', target / 'README.md')
    # what belongs at the top of the public repository (CONTRIBUTING.md, .github/): kept under boot/opencore/Public/ so
    # that it is checked here; `dotgithub` there is `.github` there
    top = ROOT / 'boot/opencore/Public'
    for source in sorted(top.rglob('*')):
        if not source.is_file():
            continue
        relative = source.relative_to(top).as_posix()
        if relative.startswith('dotgithub/'):
            relative = '.github/' + relative[len('dotgithub/'):]
        destination = target / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)
    print(f'{len(names)} files written to {target}')
    return 0


def main(argv):
    if argv[:1] == ['list']:
        print('\n'.join(public(tracked())))
        return 0
    if argv[:1] == ['check']:
        return check()
    if len(argv) == 2 and argv[0] == 'export':
        return export(argv[1])
    print(__doc__.strip().split('\n\n')[0], file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
