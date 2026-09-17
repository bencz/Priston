"""Check that CMake embeds every shader byte, including terminal newlines."""
import pathlib
import re
import sys


def main():
    source_root, header = map(pathlib.Path, sys.argv[1:])
    embedded = dict(re.findall(
        rb'inline constexpr char (\w+)\[\] = R"PT_SHADER\((.*?)\)PT_SHADER";',
        header.read_bytes(), re.S))
    shaders = sorted(source_root.glob("*/*"))
    shaders = [p for p in shaders if p.suffix in {".glsl", ".hlsl"}]
    if not shaders or len(embedded) != len(shaders):
        raise RuntimeError("embedded shader inventory differs from the source inventory")
    for path in shaders:
        if embedded.get(path.stem.encode("ascii")) != path.read_bytes():
            raise RuntimeError(f"embedded shader bytes differ: {path}")
    print(f"{len(shaders)} embedded shaders match their source bytes")


if __name__ == "__main__":
    main()
