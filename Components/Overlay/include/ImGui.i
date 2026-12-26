%module(package="Ogre", directors="1") ImGui
%{
#include "imgui.h"
%}

#define IMGUI_API

%include stdint.i
%include typemaps.i

// ignore va list methods
%ignore ImGui::TextV;
%ignore ImGui::TextColoredV;
%ignore ImGui::TextDisabledV;
%ignore ImGui::TextWrappedV;
%ignore ImGui::LabelTextV;
%ignore ImGui::LogTextV;
%ignore ImGui::BulletTextV;
%ignore ImGui::TreeNodeV;
%ignore ImGui::TreeNodeExV;
%ignore ImGui::SetTooltipV;
%ignore ImGui::SetItemTooltipV;
%ignore ImGui::DebugLogV;
%ignore ImGuiSelectionBasicStorage;
%ignore ImGuiTextFilter::_Items;

// varargs are not passed, so print the string as is instead of using it as format
%typemap(check) (const char* fmt, ...) {
    $2 = (void*)$1;
    $1 = (char*)"%s";
}
// restore the string, so freearg releases what was allocated
%typemap(argout) (const char* fmt, ...) {
    $1 = (char*)$2;
}

// not needed in high level languages
%ignore ImGuiTextBuffer;

#ifdef SWIGCSHARP
%ignore ImDrawFlags_InvalidMask_;
#endif

#ifdef SWIGPYTHON
%typemap(in) ImTextureID {
    size_t argp;
    int res = SWIG_AsVal_size_t($input, &argp);
    if(SWIG_IsOK(res))
        $1 = ($ltype)(argp);
    else
        %argument_fail(SWIG_TypeError, "size_t", $symname, $argnum);
}
%typecheck(SWIG_TYPECHECK_POINTER) ImTextureID {
    $1 = true; // actual check in the typemap
}

%typemap(in) ImTextureRef {
    size_t argp;
    int res = SWIG_AsVal_size_t($input, &argp);
    if(SWIG_IsOK(res))
        $1 = $ltype((ImTextureID)argp);
    else
        %argument_fail(SWIG_TypeError, "size_t", $symname, $argnum);
}
%typecheck(SWIG_TYPECHECK_POINTER) ImTextureRef {
    $1 = true; // actual check in the typemap
}

// accept sequences instead of ImVec2/ImVec4, like the Ogre Vector typemaps
%include "OgreSwigTypemaps.i"
TYPEMAP_SEQUENCE_FOR(ImVec2, len == 2, "Sequence[float] of length 2", &temp.x)
TYPEMAP_SEQUENCE_FOR(ImVec4, len == 4, "Sequence[float] of length 4", &temp.x)

%typemap(in) float[4], float[3], float[2] {
    void* argp;
    int res = SWIG_ConvertPtr($input, &argp, $descriptor(ImVec4*), $disown);
    if (SWIG_IsOK(res)) {
        $1 = ($ltype)argp;
    } else {
        %argument_fail(SWIG_TypeError, "ImVec4", $symname, $argnum);
    }
}

// match the signature of the by value variants
%typemap(argout) float[4], float[3], float[2] {
    $result = SWIG_AppendOutput($result, SWIG_NewPointerObj($1, $descriptor(ImVec4*), 0));
}

// for PlotHistogram, PlotLines
%typemap(in) (const float* values, int values_count) (Py_buffer view, bool has_view = false)
{
    int res = PyObject_GetBuffer($input, &view, PyBUF_CONTIG_RO | PyBUF_FORMAT);
    if (res < 0) {
        SWIG_fail;
    }
    has_view = true;

    if(view.ndim != 1 || strcmp(view.format, "f") != 0) {
        %argument_fail(SWIG_TypeError, "array(f)", $symname, $argnum);
    }

    $1 = ($ltype)view.buf;
    $2 = view.len / sizeof(float);
}
%typemap(freearg) (const float* values, int values_count) {
    if (has_view$argnum) PyBuffer_Release(&view$argnum);
}

%typecheck(SWIG_TYPECHECK_STRING) (const float* values, int values_count) {
    $1 = true; // actual check in the typemap
}

// Allow using a writable buffer as the InputText buffer. Its length is used as buf_size.
%typemap(in) (char* buf, size_t buf_size) (Py_buffer view, bool has_view = false)
{
    if (!PyObject_CheckBuffer($input)) {
        %argument_fail(SWIG_TypeError, "writable buffer", $symname, $argnum);
    }
    int res = PyObject_GetBuffer($input, &view, PyBUF_CONTIG | PyBUF_FORMAT);
    if (res < 0) {
        PyErr_Clear();
        %argument_fail(SWIG_TypeError, "writable buffer", $symname, $argnum);
    }
    has_view = true;
    if (view.itemsize != 1 || view.len <= 0 || !memchr(view.buf, '\0', (size_t)view.len)) {
        %argument_fail(SWIG_TypeError, "null-terminated writable byte buffer", $symname, $argnum);
    }
    $1 = (char*)view.buf;
    $2 = (size_t)view.len;
}
%typemap(freearg) (char* buf, size_t buf_size) {
    if (has_view$argnum) PyBuffer_Release(&view$argnum);
}
%typecheck(SWIG_TYPECHECK_STRING) (char* buf, size_t buf_size) {
    $1 = PyObject_CheckBuffer($input);
}

%typecheck(SWIG_TYPECHECK_STRING) float[4], float[3], float[2] {
    $1 = true; // actual check in the typemap
}

%rename("__version__") "IMGUI_VERSION";

// strip duplicate namespace for ImGuiSomething_FlagName flags
%rename("%(strip:[ImGui])s", regextarget=1) "^ImGui.+_.+";
#endif

%apply bool* INOUT { bool* p_open };
%apply bool* INOUT { bool* v };
%apply float* INOUT { float* v };
%apply int* INOUT { int* v };
%include "imgui.h"

%extend ImGuiStyle
{
    const ImVec4& getColor(int i) const {
        return $self->Colors[i];
    }

    void setColor(int i, const ImVec4& v) {
        $self->Colors[i] = v;
    }
}
