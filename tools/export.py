"""Export the current source snapshot into a new repository with no inherited log."""
from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess


def snapshot(root: Path, destination: Path, bundle: Path | None = None) -> Path:
    root, destination = root.resolve(), destination.expanduser().resolve()
    if destination.exists():
        raise ValueError(f"Destination exists; never overwritten: {destination}")
    if destination.is_relative_to(root) or root.is_relative_to(destination):
        raise ValueError("Export to a separate directory outside the source workspace")
    if bundle is not None:
        bundle = bundle.expanduser().resolve()
        if bundle.exists() or bundle.is_relative_to(destination) or bundle.is_relative_to(root):
            raise ValueError("Bundle must be a new file outside source and destination")
    output = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"], cwd=root,
    )
    files = sorted(set(os.fsdecode(name) for name in output.split(b"\0") if name))
    if not files:
        raise ValueError("Refusing to export an empty source tree")
    for name in files:
        path = Path(name)
        if path.is_absolute() or ".." in path.parts or ".git" in path.parts:
            raise ValueError(f"Unsafe export path: {name}")
    destination.mkdir(parents=True)
    for name in files:
        source, target = root / name, destination / name
        if not source.exists() and not source.is_symlink():
            continue  # Deleted tracked files remain deleted in the new baseline.
        target.parent.mkdir(parents=True, exist_ok=True)
        if source.is_symlink():
            target.symlink_to(os.readlink(source))
        else:
            shutil.copy2(source, target)
    # No remote, old objects, authors or previous branches are imported. Identity
    # is supplied to this one command, without changing local/global Git config.
    subprocess.run(["git", "init", "-q", "-b", "main", str(destination)], check=True)
    subprocess.run(["git", "add", "--all"], cwd=destination, check=True)
    subprocess.run(["git", "-c", "user.name=ICS Framework", "-c",
                    "user.email=ics-framework@users.noreply.github.com", "commit", "-q",
                    "-m", "Initial self-study framework: selectable ISA and Arch Linux tooling"],
                   cwd=destination, check=True)
    if bundle is not None:
        bundle.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "bundle", "create", str(bundle), "main"], cwd=destination, check=True)
    print(f"Exported {len(files)} source paths to {destination} (one initial commit)")
    if bundle:
        print(f"Offline clone: git clone {bundle} your-lab")
    return destination
