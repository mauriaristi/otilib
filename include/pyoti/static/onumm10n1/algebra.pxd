# Addition operations.

cpdef sum(object lhs, object rhs, object out = *)
cdef object __add__FX__(feomatm10n1 lhs, object rhs, object out = *)
cdef object __add__OX__(  omatm10n1 lhs, object rhs, object out = *)
cdef object __add__RX__(   dmat lhs, object rhs, object out = *)
cdef object __add__fX__( feonumm10n1 lhs, object rhs, object out = *)
cdef object __add__oX__(onumm10n1 lhs, object rhs, object out = *)
cdef object __add__rX__(coeff_t lhs, object rhs, object out = *)

# Subtraction operations.
cpdef sub(object lhs, object rhs, object out = *)
cdef object __sub__FX__(feomatm10n1 lhs, object rhs, object out = *)
cdef object __sub__OX__(  omatm10n1 lhs, object rhs, object out = *)
cdef object __sub__RX__(   dmat lhs, object rhs, object out = *)
cdef object __sub__fX__( feonumm10n1 lhs, object rhs, object out = *)
cdef object __sub__oX__(onumm10n1 lhs, object rhs, object out = *)
cdef object __sub__rX__(coeff_t lhs, object rhs, object out = *)

# Multiplication operations.
cpdef mul(object lhs, object rhs, object out = *)
cdef object __mul__FX__(feomatm10n1 lhs, object rhs, object out = *)
cdef object __mul__OX__(  omatm10n1 lhs, object rhs, object out = *)
cdef object __mul__RX__(   dmat lhs, object rhs, object out = *)
cdef object __mul__fX__( feonumm10n1 lhs, object rhs, object out = *)
cdef object __mul__oX__(onumm10n1 lhs, object rhs, object out = *)
cdef object __mul__rX__(coeff_t lhs, object rhs, object out = *)

# Division operations.
cpdef div(object lhs, object rhs, object out = *)
cdef object __div__FX__(feomatm10n1 lhs, object rhs, object out = *)
cdef object __div__OX__(  omatm10n1 lhs, object rhs, object out = *)
cdef object __div__RX__(   dmat lhs, object rhs, object out = *)
cdef object __div__fX__( feonumm10n1 lhs, object rhs, object out = *)
cdef object __div__oX__(onumm10n1 lhs, object rhs, object out = *)
cdef object __div__rX__(coeff_t lhs, object rhs, object out = *)

cpdef dot_product(object lhs,  object rhs,    object out = *)
cpdef dot(        object lhs,  object rhs,    object out = *)
cpdef matmul(     object lhs,  object rhs,    object out = *)
cpdef inv(        object arr,                 object out = *)
cpdef det(        object arr,                 object out = *, object singular = *)
cpdef lu_factor(  object A,                   object out = *)
cpdef lu_solve(   object lu_and_piv, object b, object out = *)
cpdef transpose(  object arr,                 object out = *)
cpdef norm(       object arr, coeff_t p = *,  object out = *)
