# Save and read: binary files of diagonal scalars and arrays (format: diagonal/io/io.h).

import os as _os


# ********************************************************************************************************
def _io_path(filename):
    """
    Encode a file name for the C layer.

    Parameters
    ----------
    filename : str or bytes or os.PathLike
        Path of the file.

    Returns
    -------
    bytes
        The path in the file system encoding, without a terminating NUL.

    Raises
    ------
    ValueError
        If the name is empty or contains a NUL character.
    """

    path = _os.fsencode(filename)

    if len(path) == 0:

        raise ValueError("the file name is empty")

    # end if

    if b"\0" in path:

        raise ValueError("the file name contains a NUL character")

    # end if

    return path

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _io_raise(status, filename, reading):
    """
    Raise the Python exception that matches a native save/read status.

    Parameters
    ----------
    status : int
        A nonzero ``DGIO_ERR_*`` code.
    filename : str or bytes or os.PathLike
        The file involved, for the message.
    reading : bool
        True when reading, so that a missing file raises ``FileNotFoundError``.

    Raises
    ------
    FileNotFoundError
        Reading a file that does not exist.
    OSError
        The file cannot be opened, read or written.
    ValueError
        The file is not a valid diagonal file, holds another type, or the object cannot be saved.
    """

    message = (<bytes> dgio_strerror(status)).decode()
    name = _os.fsdecode(filename)

    if status == DGIO_ERR_OPEN:

        if reading and not _os.path.exists(name):

            raise FileNotFoundError("no such file: '%s'" % name)

        # end if

        raise OSError("%s: '%s'" % (message, name))

    # end if

    if status == DGIO_ERR_IO:

        raise OSError("%s: '%s'" % (message, name))

    # end if

    raise ValueError("%s: '%s'" % (message, name))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def save(arr, filename):
    """
    Save a diagonal scalar or array to a binary file.

    The file keeps everything needed to rebuild the object exactly: type, shape, truncation and
    active orders, the active bases (including bases whose coefficients are zero) and every
    coefficient. Read it back with ``read``.

    Parameters
    ----------
    arr : dotinum or arrdo or domat
        The object to save.
    filename : str or os.PathLike
        Path of the file to create; an existing file is overwritten.

    Raises
    ------
    TypeError
        If ``arr`` is not a diagonal scalar or array.
    ValueError
        If the file name is empty, or the object cannot be represented in the format.
    OSError
        If the file cannot be created or written.

    Examples
    --------
    >>> x = e([1, 2], order=2)
    >>> save(x, "x.ssoti")
    >>> read("x.ssoti").active_bases
    (1, 2)
    """

    cdef bytes path = _io_path(filename)
    cdef const char *c_path = path
    cdef int status
    cdef uint64_t shape_buf[31]
    cdef uint64_t ndim_val
    cdef int32_t d
    cdef tuple logical

    if isinstance(arr, dotinum):

        with nogil:

            status = doti_save(c_path, &(<dotinum> arr).num)

        # end with

    elif isinstance(arr, (domat, arrdo)):

        # Version 2 records the logical shape (0 to 31 dimensions) and layout.
        logical = arr.shape
        ndim_val = <uint64_t>len(logical)

        if ndim_val > DGIO_MAX_NDIM:

            raise ValueError(_ndmsg("rank_limit", "pyoti.diagonal.dense", DGIO_MAX_NDIM))

        # end if

        for d in range(ndim_val):

            shape_buf[d] = logical[d]

        # end for

        if isinstance(arr, domat):

            with nogil:

                status = oarrdss_save_shape(c_path, &(<domat> arr).arr, ndim_val, shape_buf)

            # end with

        else:

            with nogil:

                status = arrdo_save(c_path, &(<arrdo> arr).arr)

            # end with

        # end if

    else:

        raise TypeError("cannot save an object of type %s" % type(arr).__name__)

    # end if

    if status != DGIO_OK:

        _io_raise(status, filename, False)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def read(filename):
    """
    Read a diagonal scalar or array saved with ``save``.

    Parameters
    ----------
    filename : str or os.PathLike
        Path of the file.

    Returns
    -------
    dotinum or arrdo or domat
        The object the file holds, with the same type, shape, orders, active bases and coefficients
        that were saved.

    Raises
    ------
    FileNotFoundError
        If the file does not exist.
    IsADirectoryError
        If the path is a directory.
    ValueError
        If the file name is empty, or the file is not a diagonal file, is truncated or corrupt.
    OSError
        If the file cannot be opened or read.

    Examples
    --------
    >>> x = read("x.ssoti")
    >>> x.order
    2
    """

    cdef bytes path = _io_path(filename)
    cdef const char *c_path = path
    cdef dgio_info_t info
    cdef dotinum_t num
    cdef arrdo_t aos
    cdef oarrd_t soa
    cdef int status

    if _os.path.isdir(_os.fsdecode(filename)):

        raise IsADirectoryError("'%s' is a directory" % _os.fsdecode(filename))

    # end if

    if not _os.path.isfile(_os.fsdecode(filename)):

        raise FileNotFoundError("no such file: '%s'" % _os.fsdecode(filename))

    # end if

    with nogil:

        status = dgio_peek(c_path, &info)

    # end with

    if status != DGIO_OK:

        _io_raise(status, filename, True)

    # end if

    if info.type == DGIO_TYPE_SCALAR:

        num = doti_init()

        with nogil:

            status = doti_read(c_path, &num)

        # end with

        if status != DGIO_OK:

            _io_raise(status, filename, True)

        # end if

        return dotinum.wrap(num)

    # end if

    if info.type == DGIO_TYPE_AOS:

        arrdo_init_empty(&aos)

        with nogil:

            status = arrdo_read(c_path, &aos)

        # end with

        if status != DGIO_OK:

            _io_raise(status, filename, True)

        # end if

        return arrdo.wrap(aos)

    # end if

    oarrdss_init_empty(&soa)

    with nogil:

        status = oarrd_read(c_path, &soa)

    # end with

    if status != DGIO_OK:

        _io_raise(status, filename, True)

    # end if

    return domat.wrap(soa)

# end function
# --------------------------------------------------------------------------------------------------------
