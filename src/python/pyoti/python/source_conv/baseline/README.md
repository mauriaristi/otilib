# Checked-in static generation profile

`tools/regen_static.py` selects `cmod_writer.writer(..., checked_in=True)`.
The default profile remains available for generating arbitrary combinations.

These templates port the hand edits in the historical output. They are source inputs,
not copies read from the checked-in generated tree during regeneration:

- `header_order.json`: the two historical declaration orders. Explicit ordering removes
  dependence on filesystem traversal; newly added headers follow in path order.
- `aggregates/`: the small include-list templates and empty package declaration. These
  preserve historical ordering, the duplicate m10n2 header include, and terminal newlines.

The m1n1 scalar specializations and the twelve Cython `size_of_onum` helpers are emitted
by `_checked_in_template` in `cmod_writer.py`. Scalar replacement sites are checked so a
future generator change cannot silently leave the old specialization unapplied.

When changing the static generators, update the active profile templates too. A change
of the supported combinations also requires updating the aggregate lists, the driver,
and (if necessary) the declaration-order profile selection. Do not normalize historical
formatting until the checked-in generated output is deliberately regenerated in a later phase.

Layout asserts (Phase 10 item 2) are emitted for every profile, not only the checked-in one:
`_layout_asserts` in `cmod_writer.py` fills the `{num_layout_asserts}`, `{fenum_layout_asserts}`
and `{fearr_layout_asserts}` placeholders of the three `structures.h` templates, and
`_strip_layout_asserts` removes the delimited block before a header becomes Cython declarations, so
the `.pxi` output does not change.

Static arrays (Phase 10 item 3, W4) are fixed-(k, p) dense SoA arrays: `typedef oarr_t oarrmXnY_t`
(`include/oti/static/number/array/structures.h`). The array templates use the `oarr_*` accessors and
the element helpers of `src/c/static/number/array/kernels.c`, which also receives the generated block
kernels (`block_kernel_writer.library_source()`, placeholder `{block_kernels_src}`; `{nblocks}` is
the block count). The two Fortran hand edits of the array functions and division
(`array_functions_to.c.in`, `array_div_oo_to.c.in`) are gone: every combination now runs the generic
templates, so the m1-3 / n1-4 arrays no longer call the `cwrap` Fortran wrappers.
