C API Reference
================

This section documents the OTIlib C API, generated directly from the Doxygen comments in
``include/oti/`` using `Breathe <https://breathe.readthedocs.io/>`_ and
`Exhale <https://exhale.readthedocs.io/>`_.

Header layout
-------------

Dynamic OTI implementations are grouped into two subtrees under ``include/oti/``, with
single-line forwarding headers kept at the top level for backward compatibility:

* ``include/oti/full/{dense,semisparse,sparse}/`` (forwarded by ``oti/dense.h``,
  ``oti/semisparse.h``, and ``oti/sparse.h``): full hypercomplex algebras retaining all mixed
  partial derivatives up to the truncation order.
* ``include/oti/diagonal/{dense,semisparse}/`` (forwarded by ``oti/diagonal.h``): truncated-
  interaction diagonal algebras (:math:`e_i e_j = 0` for :math:`i \neq j`, pure powers up to
  truncation order :math:`m`, linear :math:`1 + k m` order-major storage, zero precomputed
  multiplication tables, and zero ``dhelpl_t`` in diagonal arithmetic).

Diagonal C API overview
-----------------------

Umbrella headers:

* ``oti/diagonal.h`` — includes both diagonal semi-sparse and diagonal dense APIs.
* ``oti/diagonal/semisparse.h`` — diagonal semi-sparse API (sorted active bases ``p_bases``).
* ``oti/diagonal/dense.h`` — diagonal dense API (compact ``dotinum_t`` over implicit bases
  ``1..nact``, reusing the shared ``OTI_META_DIAG_DENSE`` SoA/Gauss/CSR kernels).

Main diagonal types:

* Scalars: ``dssotinum_t`` (semi-sparse), ``dotinum_t`` (dense).
* SoA arrays: ``oarrdss_t`` / ``oarrdss_lu_t`` (semi-sparse), ``oarrd_t`` / ``oarrd_lu_t`` (dense).
* AoS arrays: ``arrdss_t`` (semi-sparse), ``arrdo_t`` (dense).
* Gauss-point arrays: ``feoarrdss_t`` (semi-sparse), ``feoarrd_t`` (dense).
* Sparse matrices: ``lildss_t`` / ``csrdss_t`` (semi-sparse), ``lild_t`` / ``csrd_t`` (dense).
* Binary I/O: ``'OTG'`` version 1 format (``DGIO_SUB_BASES = 1``, ``DGIO_SUB_DENSE = 2``),
  implemented in ``include/oti/diagonal/semisparse/io/io.h`` and
  ``include/oti/diagonal/dense/io/io.h``.

.. note::
   The ``include/oti/static/`` subdirectory is intentionally **not** documented here. It contains
   17 near-duplicate ``onummMnN`` variant headers (``onumm1n1/``, ``onumm1n2/``, ... ``onumm10n2/``),
   one per fixed ``(m, n)`` order/basis-count combination, each repeating the same array/scalar API
   for that fixed size. The top-level umbrella header, ``include/oti/static.h``, *is* documented
   below — it explains the ``onummMnN`` naming convention each excluded variant implements.

.. toctree::
   :maxdepth: 2

   capi_generated/capi_root
