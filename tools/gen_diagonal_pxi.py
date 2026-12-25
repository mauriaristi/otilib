"""
Generate the Cython declarations of the diagonal C API from its headers (PLAN-diagonal.md Phases 4-5).

Writes ``diagonal.pxi``, ``diagonal_utils.pxi``, ``diagonal_io.pxi``, ``diagonal_gauss.pxi``,
``diagonal_csr.pxi``, and ``diagonal_dense.pxi`` into the output directory. Re-run it whenever one
of those headers changes; never edit the generated files by hand.

Usage::

    python tools/gen_diagonal_pxi.py include include/pyoti/c_otilib
"""

import re
import sys
from pathlib import Path


# Header groups of each generated file, relative to include/oti/diagonal/<subdir>/.
GROUPS = {
    "diagonal.pxi": (
        "semisparse",
        "oti/diagonal/semisparse.h",
        "structures, scalar, SoA, linear algebra and AoS",
        [
            "scalar/structures.h",
            "scalar/base.h",
            "scalar/algebra.h",
            "scalar/functions.h",
            "soa/structures.h",
            "soa/base.h",
            "soa/algebra.h",
            "soa/linalg.h",
            "array/array.h",
        ],
    ),
    "diagonal_utils.pxi": (
        "semisparse",
        "oti/diagonal/semisparse.h",
        "order and derivative plumbing, truncated products, rom_eval, interp1d",
        ["scalar/utils.h", "soa/utils.h"],
    ),
    "diagonal_io.pxi": (
        "semisparse",
        "oti/diagonal/semisparse.h",
        "save / read ('OTG' v1)",
        ["io/io.h"],
    ),
    "diagonal_gauss.pxi": (
        "semisparse",
        "oti/diagonal/semisparse.h",
        "Gauss-point types",
        ["gauss/gauss.h"],
    ),
    "diagonal_csr.pxi": (
        "semisparse",
        "oti/diagonal/semisparse.h",
        "CSR builder and view",
        ["csr/csr.h"],
    ),
    "diagonal_dense.pxi": (
        "dense",
        "oti/diagonal/dense.h",
        "diagonal dense scalar dotinum_t and OTI_META_DIAG_DENSE wrappers",
        [
            "scalar/structures.h",
            "scalar/base.h",
            "scalar/algebra.h",
            "scalar/functions.h",
            "scalar/utils.h",
            "soa/soa.h",
            "aos/aos.h",
            "io/io.h",
            "gauss/gauss.h",
            "csr/csr.h",
        ],
    ),
}

# Constants already declared in earlier .pxi files (dense.pxi / include guards / non-enum macros).
SKIP_DEFINES = {
    "OARR_DET_ERROR",
    "OARR_DET_EXACT",
    "ARRDSS_W",
}

# Unary elementary functions declared via DSSOTI_DECL_UNARY / DOTI_DECL_UNARY.
UNARY_MACRO = re.compile(r"^DSSOTI_DECL_UNARY\((\w+)\)\s*$", flags=re.M)
DOTI_UNARY_MACRO = re.compile(r"^DOTI_DECL_UNARY\((\w+)\)\s*$", flags=re.M)

# Python keywords cannot name Cython arguments; they get a trailing underscore.
KEYWORDS = (
    "in|is|from|lambda|def|class|pass|del|global|not|and|or|with|as|yield|import|print|"
    "exec|async|await|None|True|False"
)


def strip_comments(text):
    """Remove C block and line comments."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def preprocess_diagonal(text):
    """Expand DSSOTI_DECL_UNARY / DOTI_DECL_UNARY and strip static asserts before scanning."""
    text = UNARY_MACRO.sub(
        lambda m: (
            "int dssoti_{0}_to(const dssotinum_t* num, dssotinum_t* res);\n"
            "dssotinum_t dssoti_{0}(const dssotinum_t* num);".format(m.group(1))
        ),
        text,
    )
    text = DOTI_UNARY_MACRO.sub(
        lambda m: (
            "int doti_{0}_to(const dotinum_t* num, dotinum_t* res);\n"
            "dotinum_t doti_{0}(const dotinum_t* num);".format(m.group(1))
        ),
        text,
    )
    text = re.sub(r"OTI_ND_STATIC_ASSERT\s*\(.*?\)\s*;", "", text, flags=re.S)
    return text


def defines(text):
    """List integer #define constants, skipping include guards and already-declared enums."""
    out = []
    pattern = r"^#define\s+([A-Z][A-Z0-9_]+)\s+(?:\(?-?\s*\d+\)?|OTI_(?:OK|ERR_[A-Z]+)\b)"
    for match in re.finditer(pattern, text, flags=re.M):
        name = match.group(1)
        if not name.startswith("OTI_DIAGONAL_") and name not in SKIP_DEFINES:
            out.append(name)
    return out


def structs(text):
    """Translate typedef struct {...} name; and simple typedef aliases."""
    out = []
    for match in re.finditer(r"typedef\s+struct\s*\{(.*?)\}\s*(\w+)\s*;", text, flags=re.S):
        header = "    ctypedef struct {}:".format(match.group(2))
        out.append(header)
        for field in match.group(1).split(";"):
            field = " ".join(field.split())
            if field:
                field = re.sub(r"\s*\*\s*", "* ", field)
                out.append("        " + field)
        out.append("")

    for match in re.finditer(r"typedef\s+(\w+)\s+(\w+)\s*;", text):
        out.append("    ctypedef {} {}".format(match.group(1), match.group(2)))
        out.append("")

    return out


def prototypes(text):
    """List function prototypes including static inline definitions."""
    text = re.sub(r"typedef\s+struct\s*\{.*?\}\s*\w+\s*;", "", text, flags=re.S)
    text = re.sub(r"typedef\s+\w+\s+\w+\s*;", "", text)
    text = re.sub(r"^#.*$", "", text, flags=re.M)
    out = []
    start = 0
    pattern = re.compile(
        r"(static\s+inline\s+)?([A-Za-z_][\w\s\*]*?)\b(\w+)\s*\(([^()]*)\)\s*([;{])",
        flags=re.S,
    )

    while True:
        match = pattern.search(text, start)
        if not match:
            break

        ret = re.sub(r"\s*\*\s*$", "*", " ".join(match.group(2).split()))
        args = " ".join(match.group(4).split())
        if args == "void":
            args = ""

        args = re.sub(r"\s*\*\s*", "* ", args).replace("* ,", "*,")
        args = re.sub(r"\b(" + KEYWORDS + r")\b(?=\s*(,|$))", r"\1_", args)
        out.append("{} {}({})".format(ret, match.group(3), args))

        if match.group(5) == "{":
            depth, index = 1, match.end()
            while depth:
                depth += {"{": 1, "}": -1}.get(text[index], 0)
                index += 1
            start = index
        else:
            start = match.end()

    return out


def wrap(line, indent=4, width=106):
    """Wrap a declaration at its commas so it fits width."""
    first = " " * indent + line
    if len(first) <= width:
        return [first]

    column = first.index("(") + 1
    parts = first.split(", ")
    lines, current = [], parts[0]
    for k, part in enumerate(parts[1:], 1):
        if len(current) + 2 + len(part) + (k < len(parts) - 1) <= width:
            current = current + ", " + part
        else:
            lines.append(current + ",")
            current = " " * column + part
    lines.append(current)
    return lines


def main():
    base_root = Path(sys.argv[1]) / "oti" / "diagonal"
    outdir = Path(sys.argv[2])
    outdir.mkdir(parents=True, exist_ok=True)

    for fname, (subdir, inc_header, title, headers) in GROUPS.items():
        root = base_root / subdir
        lines = [
            "# Diagonal C declarations: {}.".format(title),
            "# GENERATED from include/oti/diagonal/{}/**/*.h (PLAN-diagonal.md) by".format(subdir),
            "# tools/gen_diagonal_pxi.py; re-run it when a diagonal header changes.",
            "# Do not edit by hand.",
            'cdef extern from "{}" nogil:'.format(inc_header),
            "",
        ]

        for header in headers:
            raw = (root / header).read_text()
            consts = defines(raw)
            text = preprocess_diagonal(strip_comments(raw))
            lines.append("    # " + header)

            if consts:
                lines.append("    cdef enum:")
                lines.extend("        " + name for name in consts)
                lines.append("")

            lines.extend(structs(text))
            for proto in prototypes(text):
                lines.extend(wrap(proto))
            lines.append("")

        (outdir / fname).write_text("\n".join(lines).rstrip() + "\n")


if __name__ == "__main__":
    main()
