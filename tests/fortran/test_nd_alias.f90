! ********************************************************************************************************
! Regression test of review finding H1 (reports/2026-11-14-ndarray-agy-review/review.md): a result that
! is also an operand, call nd_neg(x, x), was deallocated before the C kernel read it (heap use after
! free under AddressSanitizer). Every call below passes the same allocatable array as an input and as
! the result and checks the values; the ASan build (CMAKE_C_FLAGS with -fsanitize) must run it clean.
! Uses the module nd_test_util of src/fortran/ndarray/tests for the pass / fail counting.
! ********************************************************************************************************
program test_nd_alias

  use, intrinsic :: iso_c_binding, only: c_int
  use oti_real_ndarray
  use nd_test_util
  implicit none

  call t_unary()
  call t_binary()
  call t_reduce()
  call t_matmul()
  call t_linalg()
  call t_sections()
  call t_solve()
  call t_failing()
  call t_failing_wrap()
  call t_failing_empty()
  call summary('test_nd_alias')

contains

  ! ******************************************************************************************************
  ! nd_neg(x, x) and nd_abs(x, x), rank 1 and rank 2.
  subroutine t_unary()
    real(dp), allocatable :: x(:), m(:, :)
    integer :: st

    x = [1.0_dp, -2.0_dp, 3.0_dp, -4.0_dp]
    call nd_neg(x, x, stat=st)
    call check(st == OTI_OK .and. allocated(x), 'nd_neg(x, x): status OK, x allocated')
    call check(size(x) == 4, 'nd_neg(x, x): size 4')
    if (size(x) == 4) call check(all(x == [-1.0_dp, 2.0_dp, -3.0_dp, 4.0_dp]), 'nd_neg(x, x): values')

    call nd_abs(x, x, stat=st)
    call check(st == OTI_OK .and. size(x) == 4, 'nd_abs(x, x): status OK')
    if (size(x) == 4) call check(all(x == [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]), 'nd_abs(x, x): values')

    allocate(m(2, 3))
    m = reshape([1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp, 5.0_dp, 6.0_dp], [2, 3])
    call nd_neg(m, m, stat=st)
    call check(st == OTI_OK .and. all(shape(m) == [2, 3]), 'nd_neg(m, m) rank 2: status OK, shape (2, 3)')
    if (all(shape(m) == [2, 3])) then
      call check(all(m == -reshape([1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp, 5.0_dp, 6.0_dp], [2, 3])), &
                 'nd_neg(m, m) rank 2: values')
    end if
  end subroutine t_unary
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! One binary operation with the result aliasing the first, the second and both operands.
  subroutine t_binary()
    real(dp), allocatable :: x(:), y(:)
    integer :: st

    x = [1.0_dp, 2.0_dp, 3.0_dp]
    y = [10.0_dp, 20.0_dp, 30.0_dp]
    call nd_add(x, y, x, stat=st)
    call check(st == OTI_OK .and. size(x) == 3, 'nd_add(x, y, x): status OK')
    if (size(x) == 3) call check(all(x == [11.0_dp, 22.0_dp, 33.0_dp]), 'nd_add(x, y, x): values')

    call nd_sub(y, x, x, stat=st)
    call check(st == OTI_OK .and. size(x) == 3, 'nd_sub(y, x, x): status OK')
    if (size(x) == 3) call check(all(x == [-1.0_dp, -2.0_dp, -3.0_dp]), 'nd_sub(y, x, x): values (y - x)')

    call nd_mul(x, x, x, stat=st)
    call check(st == OTI_OK .and. size(x) == 3, 'nd_mul(x, x, x): status OK')
    if (size(x) == 3) call check(all(x == [1.0_dp, 4.0_dp, 9.0_dp]), 'nd_mul(x, x, x): values')

    call nd_add(x, 1.0_dp, x, stat=st)
    call check(st == OTI_OK .and. size(x) == 3, 'nd_add(x, scalar, x): status OK')
    if (size(x) == 3) call check(all(x == [2.0_dp, 5.0_dp, 10.0_dp]), 'nd_add(x, scalar, x): values')
  end subroutine t_binary
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! A reduction whose result is its own operand: nd_sum(x, x, dim = 1, keepdims) replaces x by (1,).
  subroutine t_reduce()
    real(dp), allocatable :: x(:)
    integer :: st

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]
    call nd_sum(x, x, dim=1, keepdims=.true., stat=st)
    call check(st == OTI_OK .and. allocated(x), 'nd_sum(x, x, dim=1, keepdims): status OK')
    if (allocated(x)) then
      call check(size(x) == 1, 'nd_sum(x, x, dim=1, keepdims): size 1')
      if (size(x) == 1) call check(x(1) == 10.0_dp, 'nd_sum(x, x, dim=1, keepdims): value 10')
    end if
  end subroutine t_reduce
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! matmul with the result aliasing an operand (the temporary of contracts 3.4 holds the product).
  subroutine t_matmul()
    real(dp), allocatable :: a(:, :), b(:, :)
    real(dp) :: want(2, 2), a0(2, 2), b0(2, 2)
    integer :: st

    a0 = reshape([1.0_dp, 3.0_dp, 2.0_dp, 4.0_dp], [2, 2])
    b0 = reshape([5.0_dp, 7.0_dp, 6.0_dp, 8.0_dp], [2, 2])

    a = a0
    b = b0
    call nd_matmul(a, b, a, stat=st)
    want = matmul(a0, b0)
    call check(st == OTI_OK .and. all(shape(a) == [2, 2]), 'nd_matmul(a, b, a): status OK')
    if (all(shape(a) == [2, 2])) call check(all(a == want), 'nd_matmul(a, b, a): values')

    a = a0
    call nd_matmul(a, a, a, stat=st)
    want = matmul(a0, a0)
    call check(st == OTI_OK .and. all(shape(a) == [2, 2]), 'nd_matmul(a, a, a): status OK')
    if (all(shape(a) == [2, 2])) call check(all(a == want), 'nd_matmul(a, a, a): values')
  end subroutine t_matmul
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! inverse in place: nd_inv(a, a).
  subroutine t_linalg()
    real(dp), allocatable :: a(:, :)
    real(dp) :: a0(2, 2), want(2, 2)
    integer :: st

    a0 = reshape([4.0_dp, 2.0_dp, 7.0_dp, 6.0_dp], [2, 2])
    a = a0
    call nd_inv(a, a, stat=st)
    want = reshape([0.6_dp, -0.2_dp, -0.7_dp, 0.4_dp], [2, 2])
    call check(st == OTI_OK .and. all(shape(a) == [2, 2]), 'nd_inv(a, a): status OK')
    if (all(shape(a) == [2, 2])) call check(all_close(reshape(a, [4]), reshape(want, [4])), &
                                            'nd_inv(a, a): values')
  end subroutine t_linalg
  ! ------------------------------------------------------------------------------------------------------

  ! ******************************************************************************************************
  ! Round 2: the result aliases an operand given as a section (overlapping, strided).
  subroutine t_sections()
    real(dp), allocatable :: x(:)
    integer :: st

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp, 5.0_dp]
    call nd_neg(x(2:4), x, stat=st)
    call check(st == OTI_OK .and. allocated(x), 'nd_neg(x(2:4), x): status OK')
    if (allocated(x)) then
      call check(size(x) == 3, 'nd_neg(x(2:4), x): size 3')
      if (size(x) == 3) call check(all(x == [-2.0_dp, -3.0_dp, -4.0_dp]), 'nd_neg(x(2:4), x): values')
    end if

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp, 5.0_dp]
    call nd_neg(x(1:5:2), x, stat=st)
    call check(st == OTI_OK .and. allocated(x), 'nd_neg(x(1:5:2), x): status OK')
    if (allocated(x)) then
      call check(size(x) == 3, 'nd_neg(x(1:5:2), x): size 3')
      if (size(x) == 3) call check(all(x == [-1.0_dp, -3.0_dp, -5.0_dp]), 'nd_neg(x(1:5:2), x): values')
    end if

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp, 5.0_dp]
    call nd_add(x(1:4), x(2:5), x, stat=st)
    call check(st == OTI_OK .and. allocated(x), 'nd_add(x(1:4), x(2:5), x): status OK')
    if (allocated(x)) then
      call check(size(x) == 4, 'nd_add(x(1:4), x(2:5), x): size 4')
      if (size(x) == 4) call check(all(x == [3.0_dp, 5.0_dp, 7.0_dp, 9.0_dp]), &
                                   'nd_add(x(1:4), x(2:5), x): values')
    end if
  end subroutine t_sections
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! nd_solve with the result aliasing an operand.
  subroutine t_solve()
    real(dp), allocatable :: a(:, :), b(:)
    real(dp) :: a0(2, 2)
    integer :: st

    a0 = reshape([4.0_dp, 1.0_dp, 1.0_dp, 3.0_dp], [2, 2])
    a = a0
    b = [1.0_dp, 2.0_dp]
    call nd_solve(a, b, b, stat=st)
    call check(st == OTI_OK .and. size(b) == 2, 'nd_solve(a, b, b): status OK')
    if (size(b) == 2) call check(all_close(b, [1.0_dp / 11.0_dp, 7.0_dp / 11.0_dp]), &
                                 'nd_solve(a, b, b): values (x = [1/11, 7/11])')

    a = a0
    call nd_solve(a, a, a, stat=st)
    call check(st == OTI_OK .and. all(shape(a) == [2, 2]), 'nd_solve(a, a, a): status OK')
    if (all(shape(a) == [2, 2])) call check(all_close(reshape(a, [4]), &
                                                      [1.0_dp, 0.0_dp, 0.0_dp, 1.0_dp]), &
                                            'nd_solve(a, a, a): the identity')
  end subroutine t_solve
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! A failing call (shapes (4) and (3) do not broadcast) leaves the aliased result as it was: still
  ! allocated, same shape, same values. (A failing call is documented to leave r untouched: the
  ! result is only replaced when the C run succeeded.)
  subroutine t_failing()
    real(dp), allocatable :: x(:)
    real(dp) :: bad(3)
    integer :: st

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]
    bad = 0.0_dp
    call nd_add(x, bad, x, stat=st)
    call check(st == OTI_ERR_SHAPE, 'nd_add(x, bad, x): OTI_ERR_SHAPE')
    call check(allocated(x), 'nd_add(x, bad, x): x still allocated')
    if (allocated(x)) then
      call check(size(x) == 4, 'nd_add(x, bad, x): x keeps its size')
      if (size(x) == 4) call check(all(x == [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]), &
                                   'nd_add(x, bad, x): x keeps its values')
    end if
  end subroutine t_failing
  ! ------------------------------------------------------------------------------------------------------

  ! ******************************************************************************************************
  ! Round 3 (checker L1): a failing call because one operand cannot be wrapped (an assumed-size dummy,
  ! OTI_ERR_SHAPE) leaves the aliased result as it was, whichever operand fails: first or second, add,
  ! matmul and solve. nd_neg(assumed_size, x) does not use x, so x is deallocated as documented.
  subroutine t_failing_wrap()
    real(dp), allocatable :: x(:), m(:, :)
    real(dp) :: buf(4)

    buf = 0.0_dp
    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]
    call add_first_bad(buf, x)
    call check(allocated(x), 'nd_add(assumed_size, x, x): x still allocated')
    if (allocated(x)) call check(size(x) == 4, 'nd_add(assumed_size, x, x): x keeps its size')
    if (allocated(x)) then
      if (size(x) == 4) call check(all(x == [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]), &
                                   'nd_add(assumed_size, x, x): x keeps its values')
    end if

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]
    call add_second_bad(buf, x)
    call check(allocated(x), 'nd_add(x, assumed_size, x): x still allocated')
    if (allocated(x)) call check(size(x) == 4, 'nd_add(x, assumed_size, x): x keeps its size')

    m = reshape([1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp], [2, 2])
    call matmul_first_bad(buf, m)
    call check(allocated(m), 'nd_matmul(assumed_size, m, m): m still allocated')
    if (allocated(m)) call check(all(m == reshape([1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp], [2, 2])), &
                                 'nd_matmul(assumed_size, m, m): m keeps its values')

    m = reshape([1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp], [2, 2])
    call solve_first_bad(buf, m)
    call check(allocated(m), 'nd_solve(assumed_size, m, m): m still allocated')
    if (allocated(m)) call check(all(m == reshape([1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp], [2, 2])), &
                                 'nd_solve(assumed_size, m, m): m keeps its values')

    x = [1.0_dp, 2.0_dp, 3.0_dp, 4.0_dp]
    call neg_first_bad(buf, x)
    call check(.not. allocated(x), 'nd_neg(assumed_size, x): x deallocated as documented')
  end subroutine t_failing_wrap
  ! ------------------------------------------------------------------------------------------------------


  ! ******************************************************************************************************
  ! Round 3b (agy R2-L2): an allocated EMPTY array (an extent of 0) that is an operand is an alias too: a
  ! failing call leaves it allocated, with its shape.
  subroutine t_failing_empty()
    real(dp), allocatable :: x(:), m(:, :)
    real(dp) :: bad(3), bad2(3, 2)
    integer :: st

    allocate(x(0))
    bad = 1.0_dp
    call nd_add(x, bad, x, stat=st)
    call check(st /= OTI_OK, 'nd_add(x(0), bad(3), x): the mismatch is reported')
    call check(allocated(x), 'nd_add(x(0), bad(3), x): empty x still allocated')
    if (allocated(x)) call check(size(x) == 0, 'nd_add(x(0), bad(3), x): x keeps its extent 0')

    allocate(m(0, 2))
    bad2 = 1.0_dp
    call nd_matmul(m, bad2, m, stat=st)
    call check(st /= OTI_OK, 'nd_matmul(m(0,2), bad2(3,2), m): the mismatch is reported')
    call check(allocated(m), 'nd_matmul(m(0,2), bad2(3,2), m): empty m still allocated')
    if (allocated(m)) call check(all(shape(m) == [0, 2]), 'nd_matmul(m(0,2), bad2, m): shape (0, 2)')
  end subroutine t_failing_empty
  ! ------------------------------------------------------------------------------------------------------


  subroutine add_first_bad(y, x)
    real(dp), intent(in) :: y(*)
    real(dp), allocatable, intent(inout) :: x(:)
    integer :: st
    call nd_add(y, x, x, stat=st)
    call check(st /= OTI_OK, 'add_first_bad: the unwrappable operand is reported')
  end subroutine add_first_bad

  subroutine add_second_bad(y, x)
    real(dp), intent(in) :: y(*)
    real(dp), allocatable, intent(inout) :: x(:)
    integer :: st
    call nd_add(x, y, x, stat=st)
    call check(st /= OTI_OK, 'add_second_bad: the unwrappable operand is reported')
  end subroutine add_second_bad

  subroutine matmul_first_bad(y, m)
    real(dp), intent(in) :: y(*)
    real(dp), allocatable, intent(inout) :: m(:, :)
    integer :: st
    call nd_matmul(y, m, m, stat=st)
    call check(st /= OTI_OK, 'matmul_first_bad: the unwrappable operand is reported')
  end subroutine matmul_first_bad

  subroutine solve_first_bad(y, m)
    real(dp), intent(in) :: y(*)
    real(dp), allocatable, intent(inout) :: m(:, :)
    integer :: st
    call nd_solve(y, m, m, stat=st)
    call check(st /= OTI_OK, 'solve_first_bad: the unwrappable operand is reported')
  end subroutine solve_first_bad

  subroutine neg_first_bad(y, x)
    real(dp), intent(in) :: y(*)
    real(dp), allocatable, intent(inout) :: x(:)
    integer :: st
    call nd_neg(y, x, stat=st)
    call check(st /= OTI_OK, 'neg_first_bad: the unwrappable operand is reported')
  end subroutine neg_first_bad

end program test_nd_alias
