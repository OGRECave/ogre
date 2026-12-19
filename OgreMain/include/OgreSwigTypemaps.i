#ifdef SWIGPYTHON
// Accept a Python sequence where a wrapped vector type is expected.
// DATA_PTR must evaluate to a pointer to the contiguous float components of temp.
%define TYPEMAP_SEQUENCE_FOR(TYPE, LEN_CHECK, DESCRIPTION, DATA_PTR)
%typemap(in) const TYPE& (TYPE temp) {
    void *argp = 0;
    int res = SWIG_ConvertPtr($input, &argp, $descriptor, $disown);
    if (SWIG_IsOK(res)) {
        $1 = ($ltype)(argp);
    } else {
        // overload resolution checks the length, but plain functions do not
        Py_ssize_t len = PySequence_Check($input) ? PySequence_Length($input) : -1;
        if (len < 0 || !(LEN_CHECK)) {
            %argument_fail(SWIG_TypeError, DESCRIPTION, $symname, $argnum);
        }
        for (Py_ssize_t i = 0; i < len; i++) {
            PyObject *o = PySequence_GetItem($input, i);
            double v = o ? PyFloat_AsDouble(o) : -1;
            Py_XDECREF(o);
            if (v == -1 && PyErr_Occurred()) {
                %argument_fail(SWIG_TypeError, DESCRIPTION, $symname, $argnum);
            }
            (DATA_PTR)[i] = (float)v;
        }
        $1 = &temp;
    }
}
%typecheck(SWIG_TYPECHECK_STRING) const TYPE& {
    if (SWIG_CheckState(SWIG_ConvertPtr($input, 0, $descriptor, SWIG_POINTER_NO_NULL))) {
        $1 = true;
    }
    // do not treat other wrapped types as sequences, e.g. a ColourValue is not a Quaternion
    else if (SWIG_Python_GetSwigThis($input)) {
        $1 = false;
    }
    else if (PySequence_Check($input))
    {
        int len = PySequence_Length($input);
        $1 = (LEN_CHECK);
    }
    else {
        $1 = false;
    }
}
%enddef
#endif
