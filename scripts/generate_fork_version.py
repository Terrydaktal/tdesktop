from pathlib import Path
import sys

from fork_version import ROOT, atomic_write, provenance, reserve


def main():
    output = Path(sys.argv[1])
    stamp = reserve(ROOT, output)
    atomic_write(
        output / "fork_version_data.h",
        f'#define TDESKTOP_FORK_BUILD_VERSION "{stamp["build_version"]}"\n'
        f'#define TDESKTOP_FORK_SOURCE_VERSION "{provenance(stamp)}"\n',
    )


if __name__ == "__main__":
    main()
