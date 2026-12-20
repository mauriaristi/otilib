"""
Create MinGW import libraries (lib<name>.dll.a) for DLLs that ship without one.

Used by cmake/MinGWImportLibs.cmake for conda-forge's libblas.dll / liblapack.dll on Windows. For
each DLL, the export names are read from ``objdump -p``, written to ``<name>.def`` and turned into
``lib<name>.dll.a`` by ``dlltool``.

Usage::

    python mingw_implib.py <objdump> <dlltool> <output_dir> <dll> [<dll> ...]
"""

import os
import re
import subprocess
import sys

# One export row of `objdump -p`: "[   0] +base[   1] 0000 dgetrf_".
EXPORT_ROW = re.compile(r"^\s*\[\s*\d+\]\s+\+base\[\s*\d+\]\s+[0-9a-fA-F]+\s+(\S+)\s*$", re.M)


# **********************************************************************************************
def dll_exports(objdump, dll):
    """
    Return the names exported by a DLL.

    Parameters
    ----------
    objdump : str
        Path of the objdump executable.
    dll : str
        Path of the DLL.

    Returns
    -------
    list of str
        The exported names, in the order of the DLL's name pointer table.
    """

    text = subprocess.run([objdump, "-p", dll], capture_output=True, text=True,
                          check=True).stdout

    marker = "[Ordinal/Name Pointer] Table"

    if marker not in text:

        raise RuntimeError("no export table found in " + dll)

    # end if

    return EXPORT_ROW.findall(text.split(marker, 1)[1])

# end function
# ----------------------------------------------------------------------------------------------


# **********************************************************************************************
def make_implib(objdump, dlltool, outdir, dll):
    """
    Write ``<name>.def`` and ``lib<name>.dll.a`` for one DLL into ``outdir``.

    Parameters
    ----------
    objdump : str
        Path of the objdump executable.
    dlltool : str
        Path of the dlltool executable.
    outdir : str
        Output directory (created if missing).
    dll : str
        Path of the DLL.

    Returns
    -------
    str
        Path of the import library.
    """

    names = dll_exports(objdump, dll)

    if not names:

        raise RuntimeError("no exported names found in " + dll)

    # end if

    dll_name = os.path.basename(dll)
    base     = os.path.splitext(dll_name)[0]
    def_file = os.path.join(outdir, base + ".def")
    implib   = os.path.join(outdir, base + ".dll.a")

    with open(def_file, "w") as f:

        f.write('LIBRARY "%s"\nEXPORTS\n' % dll_name)
        f.writelines(name + "\n" for name in names)

    # end with

    subprocess.run([dlltool, "-d", def_file, "-D", dll_name, "-l", implib], check=True)

    print("-- MinGW import library: %s (%d symbols)" % (implib, len(names)))

    return implib

# end function
# ----------------------------------------------------------------------------------------------


# **********************************************************************************************
def main(argv):
    """
    Command line entry point.

    Parameters
    ----------
    argv : list of str
        ``[objdump, dlltool, outdir, dll, ...]``.

    Returns
    -------
    int
        Exit status (0 on success).
    """

    if len(argv) < 4:

        print(__doc__, file=sys.stderr)
        return 2

    # end if

    objdump, dlltool, outdir = argv[0], argv[1], argv[2]

    os.makedirs(outdir, exist_ok=True)

    for dll in argv[3:]:

        make_implib(objdump, dlltool, outdir, dll)

    # end for

    return 0

# end function
# ----------------------------------------------------------------------------------------------


if __name__ == "__main__":

    sys.exit(main(sys.argv[1:]))

# end if
