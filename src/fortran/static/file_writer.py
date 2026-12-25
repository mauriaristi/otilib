"""
Generate the twelve C-interoperable wrappers for the native static Fortran types.

Each ``cwrapmXnY.f90`` declares the C static array ``oarrmXnY_t`` as a ``BIND(C)`` copy of the fixed-(k,
p) dense SoA descriptor (``oarr_t``: an ``ndarr_t`` of blocks, the meta pointer and the base capacity;
PLAN-ndarray.md Phase 10 item 4) and wraps the native elemental operations of ``otimXnY`` over it:
the blocks are mapped as a real ``(bstride, nblocks)`` array and gathered into the native type in
chunks, one field per block (dense colex order), then scattered back.
"""
import argparse
from itertools import combinations_with_replacement
from pathlib import Path

# Native fields use the static library's direction characters: '1'..'9', then 'A'..'Z'.
VALID_CHARS = [chr(c) for c in range(48, 58)] + [chr(c) for c in range(65, 91)]

# (name, arguments, expression on x(1:c) [and y(1:c)], extra declaration).
UNARY = (
    ('sin', 'sin(x(1:c))'), ('cos', 'cos(x(1:c))'), ('tan', 'tan(x(1:c))'),
    ('sinh', 'sinh(x(1:c))'), ('cosh', 'cosh(x(1:c))'), ('tanh', 'tanh(x(1:c))'),
    ('exp', 'exp(x(1:c))'), ('log', 'log(x(1:c))'), ('atan', 'atan(x(1:c))'),
    ('asin', 'asin(x(1:c))'), ('acos', 'acos(x(1:c))'), ('sqrt', 'x(1:c)**(0.5d0)'),
)
BINARY = (('mul_aa', 'x(1:c)*y(1:c)'), ('div_aa', 'x(1:c)/y(1:c)'))


# ********************************************************************************************************
def fields(nbases, order):
    """
    Native field names in dense block order: R, then the directions of orders 1..order, colex.

    Parameters
    ----------
    nbases, order : int
        Static truncation (m, n).

    Returns
    -------
    list of str
        One name per block.

    Examples
    --------
    >>> fields(2, 2)
    ['R', 'E1', 'E2', 'E11', 'E12', 'E22']
    """
    names = ['R']

    for p in range(1, order + 1):

        dirs = sorted(combinations_with_replacement(range(nbases), p), key=lambda t: t[::-1])
        names += ['E' + ''.join(VALID_CHARS[b + 1] for b in d) for d in dirs]

    # end for

    return names

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def wrapper(name, expression, binary=False, exponent=False):
    """
    One BIND(C) wrapper, with {mXnY} left for the template's format().

    Parameters
    ----------
    name : str
        Operation name (``oarr{mXnY}_<name>_f``).
    expression : str
        Fortran expression of the result chunk.
    binary : bool, optional
        Second array operand rhs (y).
    exponent : bool, optional
        Real exponent argument (by reference, as before).

    Returns
    -------
    str
        Subroutine source.
    """
    args = 'lhs,rhs,res' if binary else ('lhs,exponent,res' if exponent else 'lhs,res')
    out = ['', f'SUBROUTINE oarr{{mXnY}}_{name}_f({args}) BIND(C)', '',
           '   TYPE(oarr{mXnY}_t), INTENT(IN)    :: lhs']

    if binary:
        out.append('   TYPE(oarr{mXnY}_t), INTENT(IN)    :: rhs')
    if exponent:
        out.append('   REAL(c_double), INTENT(IN)        :: exponent')

    out += ['   TYPE(oarr{mXnY}_t), INTENT(INOUT) :: res',
            '   REAL(c_double), POINTER :: a(:,:), r(:,:)' + (', b(:,:)' if binary else ''),
            '   TYPE(onum{mXnY}) :: x(CHUNK_{mXnY})' + (', y(CHUNK_{mXnY})' if binary else ''),
            '   INTEGER(c_int64_t) :: n, nr, e0, e1, c' + (', nb' if binary else ''), '',
            '   CALL cw{mXnY}_blocks(lhs, a, n)', '   CALL cw{mXnY}_blocks(res, r, nr)']

    if binary:
        out += ['   CALL cw{mXnY}_blocks(rhs, b, nb)', '',
                '   IF (n == 0 .OR. nr /= n .OR. nb /= n) RETURN']
    else:
        out += ['', '   IF (n == 0 .OR. nr /= n) RETURN']

    out += ['', '   DO e0 = 1, n, CHUNK_{mXnY}', '      e1 = MIN(e0 + CHUNK_{mXnY} - 1, n)',
            '      c = e1 - e0 + 1', '      CALL cw{mXnY}_gather(a, e0, e1, x)']

    if binary:
        out.append('      CALL cw{mXnY}_gather(b, e0, e1, y)')

    out += [f'      x(1:c) = {expression}', '      CALL cw{mXnY}_scatter(x, e0, e1, r)', '   END DO',
            '', f'END SUBROUTINE oarr{{mXnY}}_{name}_f']
    return '\n'.join(out) + '\n'

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def write_files(output_dir, template=None):
    """
    Render all supported wrappers into an explicit output directory.

    Parameters
    ----------
    output_dir : pathlib.Path or str
        Destination for cwrapmXnY.f90 files.
    template : pathlib.Path or str, optional
        Wrapper template; defaults to the template beside this script.
    """
    output_dir = Path(output_dir)
    template = Path(template) if template else Path(__file__).parent / 'templates/cwrapmtemplate.f90'
    contents = template.read_text()
    output_dir.mkdir(parents=True, exist_ok=True)
    wrappers = ''.join(wrapper(name, expr) for name, expr in UNARY[:1])
    wrappers += ''.join(wrapper(name, expr, binary=True) for name, expr in BINARY)
    wrappers += ''.join(wrapper(name, expr) for name, expr in UNARY[1:])
    wrappers += wrapper('pow', 'x(1:c)**exponent', exponent=True)

    for nbases in (1, 2, 3):

        for order in (1, 2, 3, 4):

            name = f'm{nbases}n{order}'
            names = fields(nbases, order)
            gather = ''.join(f'   x(1:c)%{f} = p(e0:e1, {d + 1})\n' for d, f in enumerate(names))
            scatter = ''.join(f'   p(e0:e1, {d + 1}) = x(1:c)%{f}\n' for d, f in enumerate(names))
            rendered = contents.format(mXnY=name, nbases=nbases, order=order, nblocks=len(names),
                                       gather=gather, scatter=scatter,
                                       wrappers=wrappers.replace('{mXnY}', name))
            (output_dir / f'cwrap{name}.f90').write_text(rendered)

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


if __name__ == '__main__':

    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--template', type=Path)
    args = parser.parse_args()
    write_files(args.output_dir, args.template)

# end if
