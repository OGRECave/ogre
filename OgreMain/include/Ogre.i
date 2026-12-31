 %module(package="Ogre", directors="1") Ogre
 %{
 /* Includes the header in the wrapper code */
#include "Ogre.h"
#include "OgreArchiveFactory.h"
#include "OgreRectangle2D.h"
#include "OgreWireBoundingBox.h"
#include "OgreVertexBoneAssignment.h"
#include "OgreCodec.h"
#include "OgreZip.h"
#include "OgreParticleSystemRenderer.h"
#include "OgreParticleEmitterFactory.h"
#include "OgreParticleAffectorFactory.h"
#include "OgreScriptCompiler.h"
#include "OgreConfigDialog.h"
#include "OgreFileSystemLayer.h"
#include "OgrePredefinedControllers.h"
#include "OgrePixelCountLodStrategy.h"
#include "OgreDistanceLodStrategy.h"
#include "OgreLodStrategyManager.h"
#include "OgreDefaultDebugDrawer.h"
#include "OgreCompositorLogic.h"

using namespace Ogre;
%}

%include stdint.i
%include std_shared_ptr.i
%include std_string.i
%include std_pair.i
%include std_map.i
#if !defined(SWIGCSHARP) || SWIG_VERSION >= 0x040200
%include std_unordered_map.i
#endif
%include std_list.i
%include std_set.i
%include std_array.i
#ifdef SWIGPYTHON
%include std_multimap.i
#endif
%include std_vector.i
%include exception.i
%include typemaps.i

#ifdef SWIGPYTHON
// std::map<K, T*> and std::set<T*> need these for T, unless a vector/list of T* is instantiated first
%define PTR_TRAITS(T)
%{
    namespace swig {
    template<> struct traits<T> {
        typedef pointer_category category;
        static const char* type_name() { return #T; }
    };
    }
%}
%enddef
#else
%define PTR_TRAITS(T)
%enddef
#endif
 
// so swig correctly resolves "using std::*" declarations
%inline %{
using namespace std;
%}
 
/* Parse the header file to generate wrappers */
#define _OgreExport
#define _OgrePrivate
#define OGRE_DEPRECATED
#define OGRE_NORETURN
#define OGRE_NODISCARD
#define OGRE_STATIC_MUTEX(arg)
#define OGRE_MUTEX(arg)
// SWIG does not understand the C++11 alignment specifier
#define alignas(x)

typedef long int time_t;

%feature("autodoc", "1");
%feature("director") *::Listener;
#ifdef SWIGPYTHON
%feature("compactdefaultargs");
// should be turned on globally if all renames are in place
%feature("flatnested") Ogre::MaterialManager::Listener;
%feature("flatnested") Ogre::SceneManager::Listener;
#endif

%ignore *::operator=;  // needs rename to wrap
%ignore *::setUserAny; // deprecated
%ignore *::getUserAny; // deprecated
%ignore *::getSingletonPtr; // only expose the non ptr variant
%ignore Ogre::Exception::getNumber; // deprecated
%ignore Ogre::ExceptionFactory::throwExceptionEx; // deprecated
%rename(OgreException) Ogre::Exception; // confilcts with Python Exception

#ifdef __ANDROID__
%{
#include <android/native_window_jni.h>
static JavaVM *cached_jvm = 0;

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *jvm, void *reserved) {
  cached_jvm = jvm;
  return JNI_VERSION_1_2;
}

JNIEnv* OgreJNIGetEnv() {
  JNIEnv *env;
  jint rc = cached_jvm->GetEnv((void **)&env, JNI_VERSION_1_2);
  if (rc == JNI_EDETACHED)
    throw std::runtime_error("current thread not attached");
  if (rc == JNI_EVERSION)
    throw std::runtime_error("jni version not supported");
  return env;
}
%}
#endif

#ifdef SWIG_DIRECTORS
%feature("director:except") {
    if ($error != NULL) {
        throw Swig::DirectorMethodException();
    }
}
#endif

#ifdef SWIGCSHARP
  %apply void *VOID_INT_PTR {void *}
  // raw pixel and stream buffers are passed as an IntPtr, so that the caller can
  // pin a managed array for the duration of the call
  %apply void *VOID_INT_PTR {unsigned char *}
  %apply void *VOID_INT_PTR {const unsigned char *}

  %typemap(csvarout) void *, unsigned char * %{
    get {
	  global::System.IntPtr cPtr = $imcall;
	  if (OgrePINVOKE.SWIGPendingException.Pending) throw OgrePINVOKE.SWIGPendingException.Retrieve();
	  return cPtr;
	}
  %}
#endif

// buffers passed in from a managed runtime are owned by the caller, so Ogre must
// never free them. The check runs after the arguments were converted and also
// covers overloads where the ownership flag was omitted and the C++ default
// applies (e.g. the Image constructor, where it defaults to true).
%typemap(check) (Ogre::uchar* buffer, bool autoDelete) {
    if ($1) $2 = false;
}
%typemap(check) (Ogre::uchar* data, Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth,
                 Ogre::PixelFormat format, bool autoDelete) {
    if ($1) $6 = false;
}
%typemap(check) (void* pMem, size_t size, bool freeOnClose) {
    if ($1) $3 = false;
}

#ifdef SWIGJAVA
// NIOBUFFER maps a direct java.nio.ByteBuffer to the pointer without copying, see
// https://www.swig.org/Doc4.4/Java.html#Java_typemaps_c_to_java_types
%include <various.i>

// raw pixel and stream buffers are passed as direct ByteBuffers. The buffer must be
// allocated with allocateDirect() and stay alive as long as Ogre uses the memory.
%apply unsigned char *NIOBUFFER { unsigned char * data }
%apply unsigned char *NIOBUFFER { unsigned char * buffer }
%apply unsigned char *NIOBUFFER { unsigned char * rgba }
%apply unsigned char *NIOBUFFER { void * buf }
%apply unsigned char *NIOBUFFER { const void * buf }
%apply unsigned char *NIOBUFFER { void * pDest }
%apply unsigned char *NIOBUFFER { void * pSource }
%apply unsigned char *NIOBUFFER { const void * pSource }
%apply unsigned char *NIOBUFFER { void * pixelData }
%apply unsigned char *NIOBUFFER { void * pMem }
%apply unsigned char *NIOBUFFER { void * buffer }
%apply unsigned char *NIOBUFFER { void * dest }
%apply unsigned char *NIOBUFFER { void * src }
%apply unsigned char *NIOBUFFER { const void * src }
%apply unsigned char *NIOBUFFER { void * dst }

// PixelBox::data has no known size, so the generated getter would be unusable
%ignore Ogre::PixelBox::data;
#endif

// convert c++ exceptions to language native exceptions
%exception {
    try {
        $action
    }
#ifdef SWIGPYTHON
    catch (Swig::DirectorException &e) { 
        SWIG_fail;
    }
    catch (std::length_error &e) {
        SWIG_exception(SWIG_IndexError, e.what());
    }
#endif
    catch (const std::exception& e) {
        SWIG_exception(SWIG_RuntimeError, e.what());
    }
}

// connect operator<< to tp_repr
%ignore ::operator<<;
%feature("python:slot", "tp_repr", functype="reprfunc") *::__repr__;

%ignore *::operator+;
%rename(__add__) *::operator+;

%ignore *::operator-;
%rename(__sub__) *::operator-;

%ignore *::operator*;
%rename(__mul__) *::operator*;

%ignore *::operator/;
%rename(__div__) *::operator/;

#ifdef SWIGJAVA
#define REPRFUNC toString
#elif defined(SWIGCSHARP)
#define REPRFUNC ToString
#else
#define REPRFUNC __repr__
#endif

%define ADD_REPR(classname)
%extend Ogre::classname {
    const std::string REPRFUNC() {
        std::ostringstream out;
        out << *$self;
        return out.str();
    }
}
%enddef

// None and an empty SharedPtr are the same thing in Python
%define SHARED_PTR_NONE(TYPE...)
#ifdef SWIGPYTHON
%typemap(in) const Ogre::SharedPtr<TYPE >& (Ogre::SharedPtr<TYPE > empty) {
    if ($input == Py_None) {
        $1 = &empty;
    } else {
        void* argp = 0;
        int res = SWIG_ConvertPtr($input, &argp, $descriptor, SWIG_POINTER_NO_NULL);
        if (!SWIG_IsOK(res))
            %argument_fail(res, "$type", $symname, $argnum);
        $1 = reinterpret_cast<$ltype>(argp);
    }
}
%typemap(in) Ogre::SharedPtr<TYPE > {
    if ($input != Py_None) {
        void* argp = 0;
        int res = SWIG_ConvertPtr($input, &argp, $&descriptor, SWIG_POINTER_NO_NULL);
        if (!SWIG_IsOK(res))
            %argument_fail(res, "$type", $symname, $argnum);
        $1 = *reinterpret_cast<$&ltype>(argp);
    }
}
%typemap(directorout) Ogre::SharedPtr<TYPE > {
    if ($input == Py_None) {
        $result = Ogre::SharedPtr<TYPE >();
    } else {
        void* argp = 0;
        int res = SWIG_ConvertPtr($input, &argp, $&descriptor, SWIG_POINTER_NO_NULL);
        if (!SWIG_IsOK(res))
            %dirout_fail(res, "$type");
        $result = *reinterpret_cast<$&ltype>(argp);
    }
}
%typecheck(SWIG_TYPECHECK_POINTER) const Ogre::SharedPtr<TYPE >& {
    $1 = $input == Py_None || SWIG_CheckState(SWIG_ConvertPtr($input, 0, $descriptor, SWIG_POINTER_NO_NULL));
}
%typecheck(SWIG_TYPECHECK_POINTER) Ogre::SharedPtr<TYPE > {
    $1 = $input == Py_None || SWIG_CheckState(SWIG_ConvertPtr($input, 0, $&descriptor, SWIG_POINTER_NO_NULL));
}
%typemap(out) Ogre::SharedPtr<TYPE > {
    $result = static_cast<bool>($1) ? SWIG_NewPointerObj(new $1_ltype($1), $&1_descriptor, SWIG_POINTER_OWN)
                                    : SWIG_Py_Void();
}
%typemap(out) const Ogre::SharedPtr<TYPE >&, Ogre::SharedPtr<TYPE >& {
    $result = static_cast<bool>(*$1) ? SWIG_NewPointerObj(SWIG_as_voidptr($1), $1_descriptor, 0)
                                     : SWIG_Py_Void();
}
#endif
%enddef

%define SHARED_PTR(classname)
// %shared_ptr(type);
%ignore Ogre::SharedPtr<Ogre::classname >::operator const shared_ptr<Ogre::classname >&;
SHARED_PTR_NONE(Ogre::classname)
%template(classname ## Ptr) Ogre::SharedPtr<Ogre::classname >;
%enddef

%shared_ptr(Ogre::Sampler);

%ignore *::operator[];
%define SEQUENCE_METHODS
{
    void __setitem__(uint i, float v) {
        if(i >= sizeof(*$self)/sizeof(float))
            throw std::length_error("out of bounds");
        (*$self)[i] = v;
    }
    size_t __len__() { return sizeof(*$self)/sizeof(float); }
    float __getitem__(uint i) {
        if(i >= sizeof(*$self)/sizeof(float))
            throw std::length_error("out of bounds");
        return (*$self)[i];
    }
}
%enddef

#ifdef SWIGJAVA
// use proper (1.5+) enums
%include "enums.swg"
// conflicts with SWIG method
%ignore *::getType;
#endif

#ifdef SWIGCSHARP
typedef uint32_t uint32;
typedef uint16_t uint16;
typedef uint8_t uint8;

%ignore Ogre::HardwareBuffer::UsageEnum;
%ignore Ogre::TextureUsage;
%csenum(simple) Ogre::Capabilities;
%csenum(simple) Ogre::GpuConstantType;
%csenum(simple) Ogre::GpuProgramParameters::ElementType;
%apply int { Ogre::Capabilities, Ogre::GpuConstantType, Ogre::GpuProgramParameters::ElementType };
%ignore Ogre::TextureUnitState::EnvMapType;
%typemap(csbase) Ogre::SceneManager::QueryTypeMask "uint";
%csmethodmodifiers *::ToString "public override";
// wrong "override" because of multiple inheritance
%csmethodmodifiers *::getMaterial "public";
%csmethodmodifiers *::getSquaredViewDepth "public";
%csmethodmodifiers *::getWorldTransforms "public";
%csmethodmodifiers *::getRenderOperation "public";
%csmethodmodifiers *::getLights "public";
%csmethodmodifiers *::queryResult "public";
%csmethodmodifiers *::createInstance "public";
%csmethodmodifiers *::loadingComplete "public";
%csmethodmodifiers *::unloadingComplete "public";
%csmethodmodifiers *::getBoundingBox "public";
%csmethodmodifiers *::getBoundingRadius "public";
%csmethodmodifiers *::getMovableType "public";
%csmethodmodifiers *::visitRenderables "public";
%csmethodmodifiers *::loadResource "public";
%csmethodmodifiers *::createAnimation "public";
%csmethodmodifiers *::getAnimation "public";
%csmethodmodifiers *::hasAnimation "public";
%csmethodmodifiers *::removeAnimation "public";
%csmethodmodifiers *::getNumAnimations "public";
%csmethodmodifiers *::getAnimation "public";
%csmethodmodifiers *::_notifyCurrentCamera "public";
%csmethodmodifiers *::_updateRenderQueue "public";
%csmethodmodifiers *::_notifyAttached "public";
%csmethodmodifiers *::setRenderQueueGroup "public";
%csmethodmodifiers *::setRenderQueueGroupAndPriority "public";
%csmethodmodifiers *::getTypeFlags "public";
%csmethodmodifiers *::viewportDestroyed "public";
%csmethodmodifiers *::viewportDimensionsChanged "public";
%csmethodmodifiers *::viewportCameraChanged "public";
%csmethodmodifiers *::createAnimableValue "public";
%csmethodmodifiers Ogre::BillboardChain::preRender "public";
#endif

// connect __getitem__
%feature("python:slot", "sq_item", functype="ssizeargfunc") *::__getitem__;

// connect __setitem__
%feature("python:slot", "sq_ass_item", functype="ssizeobjargproc") *::__setitem__;

// connect __len__
%feature("python:slot", "sq_length", functype="lenfunc") *::__len__;

// stringinterface internal
%rename("$ignore", regextarget=1) "^Cmd+";

/* these are ordered by dependancy */
%include "OgreBuildSettings.h"

#ifdef SWIGPYTHON
    #define XSTR(x) #x
    #define STR(x) XSTR(x)
    #define __version__ STR(OGRE_VERSION_MAJOR) "." STR(OGRE_VERSION_MINOR) "." STR(OGRE_VERSION_PATCH)
    #undef STR
    #undef XSTR
#endif

%include "OgrePrerequisites.h"
#ifdef SWIGPYTHON
%typemap(in, fragment=SWIG_AsPtr_frag(std::string)) const Ogre::PathString& (Ogre::PathString temp, int res = SWIG_OLDOBJ) {
  PyObject *path = PyOS_FSPath($input);
  if (!path) { PyErr_Clear(); SWIG_exception_fail(SWIG_TypeError, "expected a string or path-like object"); }
  std::string *str = 0;
  int status = SWIG_AsPtr_std_string(path, &str);
  Py_DECREF(path);
  if (!SWIG_IsOK(status) || !str) SWIG_exception_fail(SWIG_TypeError, "expected a string or path-like object");
  temp = *str;
  if (SWIG_IsNewObj(status)) delete str;
  $1 = &temp;
}
%typemap(typecheck, precedence=SWIG_TYPECHECK_STRING) const Ogre::PathString& {
  PyObject *path = PyOS_FSPath($input);
  $1 = path != 0;
  Py_XDECREF(path);
  if (!path) PyErr_Clear();
}
#endif
%include "OgrePlatform.h"
%include "OgreConfig.h"
%ignore Ogre::AllocPolicy;
%import "OgreMemoryAllocatorConfig.h"
#ifdef SWIGPYTHON
// Hash the full contiguous buffer, including embedded zeros. Keep the export until the call returns.
%feature("autodoc", "FastHash(data: buffer, hashSoFar: int = 0) -> int\n")
    Ogre::FastHash(const char* data, size_t len, uint32 hashSoFar);
%typemap(in) (const char* data, size_t len) (Py_buffer view = {})
{
    if (PyObject_GetBuffer($input, &view, PyBUF_SIMPLE) < 0)
        SWIG_fail;
    $1 = static_cast<char*>(view.buf);
    $2 = view.len;
}
%typemap(freearg) (const char* data, size_t len) {
    PyBuffer_Release(&view$argnum);
}
%typecheck(SWIG_TYPECHECK_POINTER) (const char* data, size_t len) {
    $1 = PyObject_CheckBuffer($input);
}
#endif
%include "OgreCommon.h"
#ifdef SWIGPYTHON
%clear (const char* data, size_t len);
#endif
%template(NameValueMap) std::map<std::string, std::string>;
%template(LightList) std::vector<Ogre::Light*>;
%template(UnaryOptionList) std::map<std::string, bool>;
%template(IndexMap) std::vector<unsigned short>;
ADD_REPR(TRect)
%template(Rect) Ogre::TRect<int>;
%template(FloatRect) Ogre::TRect<float>;
%ignore Ogre::findCommandLineOpts; // not needed in python

// Basic Data Types
%include "OgreException.h"
%ignore Ogre::SharedPtr::useCount;
%ignore Ogre::SharedPtr::bind;
%ignore Ogre::SharedPtr::getPointer;
%ignore Ogre::SharedPtr::setNull;
%ignore Ogre::SharedPtr::isNull;
%ignore Ogre::SharedPtr::setUseCount;
%ignore Ogre::SharedPtr::SharedPtr(std::nullptr_t);
%include "OgreSharedPtr.h"
%ignore Ogre::Any::getType; // deprecated
%ignore Ogre::Any::destroy; // deprecated
%ignore Ogre::Any::isEmpty; // deprecated
%include "OgreAny.h"
%ignore Ogre::Math::calculateTangentSpaceVector; // deprecated
%template(PlaneList) std::vector<Ogre::Plane>;
%include "OgreMath.h"
ADD_REPR(Degree)
ADD_REPR(Radian)
%template(RayTestResult) std::pair<bool, float>;
%include "OgreStringVector.h"
%template(StringList) std::vector<Ogre::String>;  // actual vector<T>
SHARED_PTR_NONE(std::vector<Ogre::String>)
%template(StringListPtr) Ogre::SharedPtr<std::vector<Ogre::String> >;
%include "OgreFileSystemLayer.h"
// Linear Algebra
%ignore Ogre::Vector<2, Ogre::Real>::Vector(float, float, float);
%ignore Ogre::Vector<2, Ogre::Real>::Vector(float, float, float, float);
%ignore Ogre::Vector<2, Ogre::Real>::xy;
%ignore Ogre::Vector<2, Ogre::Real>::xyz;
%ignore Ogre::Vector<3, Ogre::Real>::Vector(float, float);
%ignore Ogre::Vector<3, Ogre::Real>::Vector(float, float, float, float);
%ignore Ogre::Vector<3, Ogre::Real>::xyz;
%ignore Ogre::Vector<2, int>::Vector(int, int, int);
%ignore Ogre::Vector<2, int>::Vector(int, int, int, int);
%ignore Ogre::Vector<2, int>::xy;
%ignore Ogre::Vector<2, int>::xyz;
%ignore Ogre::Vector<3, int>::Vector(int, int, int, int);
%ignore Ogre::Vector<3, int>::xyz;
%ignore Ogre::Vector<4, Ogre::Real>::Vector(float, float);
%ignore Ogre::Vector<4, Ogre::Real>::Vector(float, float, float);
%include "OgreVector.h"
ADD_REPR(Vector)

%define TPL_VECTOR(N)
%ignore Ogre::VectorBase<N, Ogre::Real>::VectorBase;
%ignore Ogre::VectorBase<N, Ogre::Real>::ZERO;
%ignore Ogre::VectorBase<N, Ogre::Real>::UNIT_SCALE;
%ignore Ogre::VectorBase<N, Ogre::Real>::UNIT_X;
%ignore Ogre::VectorBase<N, Ogre::Real>::UNIT_Y;
%ignore Ogre::VectorBase<N, Ogre::Real>::UNIT_Z;
%ignore Ogre::VectorBase<N, Ogre::Real>::NEGATIVE_UNIT_X;
%ignore Ogre::VectorBase<N, Ogre::Real>::NEGATIVE_UNIT_Y;
%ignore Ogre::VectorBase<N, Ogre::Real>::NEGATIVE_UNIT_Z;
%template(VectorBase ## N) Ogre::VectorBase<N, Ogre::Real>;
%template(Vector ## N) Ogre::Vector<N, Ogre::Real>;

%extend Ogre::Vector<N, Ogre::Real> SEQUENCE_METHODS
%enddef

%ignore Ogre::VectorBase<2, int>::VectorBase;
%template(VectorBase2i) Ogre::VectorBase<2, int>;
%template(Vector2i) Ogre::Vector<2, int>;
%extend Ogre::Vector<2, int> SEQUENCE_METHODS

%ignore Ogre::VectorBase<3, int>::VectorBase;
%template(VectorBase3i) Ogre::VectorBase<3, int>;
%template(Vector3i) Ogre::Vector<3, int>;
%extend Ogre::Vector<3, int> SEQUENCE_METHODS

TPL_VECTOR(2)
TPL_VECTOR(3)
TPL_VECTOR(4)

%extend Ogre::ColourValue SEQUENCE_METHODS
%extend Ogre::Quaternion SEQUENCE_METHODS

#ifdef SWIGCSHARP
%define CS_VECTOR_OPS(N)
%extend Ogre::Vector<N, Ogre::Real> {
    %proxycode %{
    public static Vector ## N operator+(Vector ## N lhs, Vector ## N rhs) { return lhs.__add__(rhs); }
    public static Vector ## N operator-(Vector ## N lhs, Vector ## N rhs) { return lhs.__sub__(rhs); }
    public static Vector ## N operator*(Vector ## N lhs, Vector ## N rhs) { return lhs.__mul__(rhs); }
    public static Vector ## N operator/(Vector ## N lhs, Vector ## N rhs) { return lhs.__div__(rhs); }
    public float this[uint i] { get { return __getitem__(i); } set { __setitem__(i, value); } }
    %}
}
%enddef
CS_VECTOR_OPS(2);
CS_VECTOR_OPS(3);
CS_VECTOR_OPS(4);
#endif

#ifdef SWIGPYTHON
// enable implicit conversion from float to Radian
%typemap(in) const Ogre::Radian& (Ogre::Radian tmp) {
    void *argp = 0;
    int res = SWIG_ConvertPtr($input, &argp, $descriptor, $disown);
    if (SWIG_IsOK(res)) {
        $1 = ($ltype)(argp);
    }
    else if(SWIG_IsOK(SWIG_ConvertPtr($input, &argp, $descriptor(Ogre::Degree*), $disown)))
    {
        tmp = *((Ogre::Degree*)argp);
        $1 = &tmp;
    }
    else
    {
        res = SWIG_AsVal_float($input, (float*)&tmp);
        $1 = &tmp;

        if (!SWIG_IsOK(res))
            %argument_fail(SWIG_TypeError, "float (Ogre::Radian) or Ogre::Degree", $symname, $argnum);
    }
}
// accept what the typemap accepts, but let a Real overload take plain floats first
%typecheck(SWIG_TYPECHECK_DOUBLE) const Ogre::Radian& {
    $1 = SWIG_CheckState(SWIG_ConvertPtr($input, 0, $descriptor, SWIG_POINTER_NO_NULL)) ||
         SWIG_CheckState(SWIG_ConvertPtr($input, 0, $descriptor(Ogre::Degree*), SWIG_POINTER_NO_NULL)) ||
         SWIG_CheckState(SWIG_AsVal_float($input, NULL));
}

%typemap(doc, type="buffer") const void* pSource "";
%typemap(doc, type="writable buffer") void* pDest "";
%typemap(doc, type="writable buffer") void* pixelData "";

%typemap(in) void*, Ogre::uchar* {
    void* argp;
    // always allow uchar* as thats how pixel data is usually passed around
    int res = SWIG_ConvertPtr($input, &argp, $descriptor(Ogre::uchar*), $disown);
    if (SWIG_IsOK(res)) {
        $1 = ($ltype)(argp);
    } else {
        Py_buffer view;
        res = PyObject_GetBuffer($input, &view, PyBUF_CONTIG);
        if (res < 0) {
            SWIG_fail;
        }
        PyBuffer_Release(&view);
        $1 = ($ltype)view.buf;
    }
}
%typecheck(SWIG_TYPECHECK_POINTER) void*, Ogre::uchar* {
    $1 = true; // actual check in the typemap
}

// specific typemap for loadDynamicImage, to allow passing a numpy array directly
%define PYBUFFER_TO_IMAGE_DATA(buffer_var, width_var, height_var, depth_var, format_var, data_var)
    int res = PyObject_GetBuffer($input, &buffer_var, PyBUF_CONTIG | PyBUF_FORMAT);
    if (res < 0) {
        SWIG_fail;
    }

    data_var = (Ogre::uchar*)buffer_var.buf;
    int channels = 1;
    depth_var = 1;

    if (buffer_var.ndim == 2)
    {
        height_var = (Ogre::uint32)buffer_var.shape[0];
        width_var = (Ogre::uint32)buffer_var.shape[1];
    }
    else if (buffer_var.ndim == 3)
    {
        height_var = (Ogre::uint32)buffer_var.shape[0];
        width_var = (Ogre::uint32)buffer_var.shape[1];
        channels = buffer_var.shape[2];
    }
    else if(buffer_var.ndim == 4)
    {
        depth_var = (Ogre::uint32)buffer_var.shape[0];
        height_var = (Ogre::uint32)buffer_var.shape[1];
        width_var = (Ogre::uint32)buffer_var.shape[2];
        channels = buffer_var.shape[3];
    }
    else
    {
        PyBuffer_Release(&buffer_var);
        PyErr_Format(PyExc_ValueError, "ndim must be 2, 3 or 4, got: %d", buffer_var.ndim);
        SWIG_fail;
    }

    char type_char = buffer_var.format ? buffer_var.format[0] : 'B';

    // formats for 1, 3 and 4 channels of each supported data type
    Ogre::PixelFormat channel_formats[3];
    switch(type_char)
    {
    case 'B':
    case 'b':
        channel_formats[0] = Ogre::PF_L8;
        channel_formats[1] = Ogre::PF_BYTE_RGB;
        channel_formats[2] = Ogre::PF_BYTE_RGBA;
        break;
    case 'H':
        channel_formats[0] = Ogre::PF_L16;
        channel_formats[1] = Ogre::PF_SHORT_RGB;
        channel_formats[2] = Ogre::PF_SHORT_RGBA;
        break;
    case 'f':
        channel_formats[0] = Ogre::PF_FLOAT32_R;
        channel_formats[1] = Ogre::PF_FLOAT32_RGB;
        channel_formats[2] = Ogre::PF_FLOAT32_RGBA;
        break;
    default:
        PyBuffer_Release(&buffer_var);
        PyErr_Format(PyExc_ValueError, "Unsupported data type: %c", type_char);
        SWIG_fail;
    }

    switch(channels)
    {
    case 1:
        format_var = channel_formats[0];
        break;
    case 3:
        format_var = channel_formats[1];
        break;
    case 4:
        format_var = channel_formats[2];
        break;
    default:
        PyBuffer_Release(&buffer_var);
        PyErr_Format(PyExc_ValueError, "Unsupported channel count: %d", channels);
        SWIG_fail;
    }
%enddef

%typecheck(SWIG_TYPECHECK_POINTER) (Ogre::uchar* data, Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat format) {
    $1 = PyObject_CheckBuffer($input);
}

%typemap(doc, type="buffer") (Ogre::uchar* data, Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat format) "";
%typemap(in) (Ogre::uchar* data, Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat format) {
    Py_buffer view;
    PYBUFFER_TO_IMAGE_DATA(view, $2, $3, $4, $5, $1)
    PyBuffer_Release(&view);
}
// the Image only borrows the data, so keep the buffer alive as long as the Image references it
%typemap(argout) (Ogre::uchar* data, Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat format) {
    if (PyObject_SetAttrString(self, "_buffer", $input) < 0) SWIG_fail;
}

%typecheck(SWIG_TYPECHECK_POINTER) (Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat pixelFormat, void *pixelData) {
    $1 = PyObject_CheckBuffer($input);
}

%typemap(doc, type="buffer", name="data") (Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat pixelFormat, void *pixelData) "";
%typemap(in) (Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat pixelFormat, void *pixelData) {
    Py_buffer view;
    PYBUFFER_TO_IMAGE_DATA(view, $1, $2, $3, $4, $5)
    PyBuffer_Release(&view);
}
// the PixelBox only borrows the data, so keep the buffer alive as long as the PixelBox references it
%typemap(argout) (Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, Ogre::PixelFormat pixelFormat, void *pixelData) {
    if (PyObject_SetAttrString(self, "_buffer", $input) < 0) SWIG_fail;
}
// same for the constructor taking the extents as a Box
%typemap(argout) void *pixelData {
    if ($1 && PyObject_SetAttrString(self, "_buffer", $input) < 0) SWIG_fail;
}
// keep the buffer alive as long as the Image references it
%typemap(argout) (Ogre::uchar* buffer, bool autoDelete) {
    if ($1 && PyObject_SetAttrString(self, "_buffer", $input) < 0) SWIG_fail;
}
// the returned PixelBox points into the data of self, so keep self alive as long as the PixelBox references it
%typemap(ret) Ogre::PixelBox getPixelBox, Ogre::PixelBox getSubVolume {
    if (PyObject_SetAttrString($result, "_owner", self) < 0) SWIG_fail;
}
// keep the stream buffer alive as long as the MemoryDataStream references it
%typemap(argout) (void* pMem, size_t size, bool freeOnClose) {
    if ($1 && PyObject_SetAttrString(self, "_buffer", $input) < 0) SWIG_fail;
}


%include "OgreSwigTypemaps.i"
TYPEMAP_SEQUENCE_FOR(Ogre::Vector2, len == 2, "Sequence[float] of length 2", temp.ptr())
TYPEMAP_SEQUENCE_FOR(Ogre::Vector3, len == 3, "Sequence[float] of length 3", temp.ptr())
TYPEMAP_SEQUENCE_FOR(Ogre::Vector4, len == 4, "Sequence[float] of length 4", temp.ptr())
// The float typedefs are distinct names to SWIG even when Real is float, so
// methods declared with them (Pose::addVertex, Renderable::setCustomParameter)
// need their own sequence typemaps.
TYPEMAP_SEQUENCE_FOR(Ogre::Vector2f, len == 2, "Sequence[float] of length 2", temp.ptr())
TYPEMAP_SEQUENCE_FOR(Ogre::Vector3f, len == 3, "Sequence[float] of length 3", temp.ptr())
TYPEMAP_SEQUENCE_FOR(Ogre::Vector4f, len == 4, "Sequence[float] of length 4", temp.ptr())
TYPEMAP_SEQUENCE_FOR(Ogre::Quaternion, len == 4, "Sequence[float] of length 4", temp.ptr())
TYPEMAP_SEQUENCE_FOR(Ogre::ColourValue, len >= 3 && len <= 4, "Sequence[float] of length 3 or 4", temp.ptr())
#endif

%ignore Ogre::Matrix3::Orthonormalize;
%include "OgreMatrix3.h"
ADD_REPR(Matrix3)
%extend Ogre::Matrix3
{
    Ogre::Vector3 operator*(const Ogre::Vector3& v) { return *$self * v; }
}
%ignore Ogre::TransformBaseReal::extract3x3Matrix; // deprecated
%ignore Ogre::TransformBaseReal::extractQuaternion; // deprecated
%ignore Ogre::Matrix4::concatenate; // deprecated
#ifdef SWIGPYTHON
// m[row, column]
%feature("python:slot", "mp_subscript", functype="binaryfunc") Ogre::Matrix4::__getitem__;
%typemap(doc, type="tuple[int, int]", name="index") (int row, int column) "";
%typemap(in) (int row, int column) {
    if (!PyTuple_Check($input) || !PyArg_ParseTuple($input, "ii", &$1, &$2)) {
        %argument_fail(SWIG_TypeError, "tuple (row, column)", $symname, $argnum);
    }
}
#endif
%include "OgreMatrix4.h"
ADD_REPR(Matrix4)
%template(TransformBaseMatrix4) Ogre::TransformBase<4, Ogre::Real>;
%extend Ogre::Matrix4
{
    Ogre::Vector4 operator*(const Ogre::Vector4& v) { return *$self * v; }
    Ogre::Vector3 operator*(const Ogre::Vector3& v) { return *$self * v; }
    Ogre::Matrix4 operator*(const Ogre::Matrix4& m) { return *$self * m; }
    Ogre::Matrix4 operator*(const Ogre::Affine3& m) { return *$self * m; }
    Ogre::Matrix4 operator+(const Ogre::Matrix4& m) { return *$self + m; }
    Ogre::Matrix4 operator-(const Ogre::Matrix4& m) { return *$self - m; }
    Ogre::Real __getitem__(int row, int column) {
        if(row < 0 || row > 3 || column < 0 || column > 3)
            throw std::length_error("out of bounds");
        return (*$self)[row][column];
    }
}
ADD_REPR(Affine3)
%extend Ogre::Affine3
{
    Ogre::Vector4 operator*(const Ogre::Vector4& v) { return *$self * v; }
    Ogre::Vector3 operator*(const Ogre::Vector3& v) { return *$self * v; }
    Ogre::Affine3 operator*(const Ogre::Affine3& m) { return *$self * m; }
    Ogre::Matrix4 operator*(const Ogre::Matrix4& m) { return *$self * m; }
}
%include "OgreQuaternion.h"
ADD_REPR(Quaternion)
%include "OgreSimpleSpline.h"
%include "OgreRotationalSpline.h"
// Geometric Primitives
%template(Corners) std::array<Ogre::Vector3, 8>;
%template(Vector3List) std::vector<Ogre::Vector3>;
%template(Vector4List) std::vector<Ogre::Vector4>;
%include "OgreAxisAlignedBox.h"
ADD_REPR(AxisAlignedBox)
%include "OgreSphere.h"
%include "OgrePlane.h"
ADD_REPR(Plane)
%include "OgrePlaneBoundedVolume.h"
// I/O
%template(PlaneBoundedVolumeList) std::vector<Ogre::PlaneBoundedVolume>;
%include "OgreConfigOptionMap.h"
%template(ConfigOptionMap) std::map<std::string, Ogre::ConfigOption>;
%ignore Ogre::ConfigFile::load; // conflicting overloads
%ignore Ogre::ConfigFile::getSettingsIterator; // deprecated
%ignore Ogre::ConfigFile::getSectionIterator;
%template(SettingsBySectionMap) std::map<std::string, std::multimap< std::string, std::string> >;
#ifdef SWIGPYTHON
%template(SettingsMultiMap) std::multimap<std::string, std::string>;
#endif
%include "OgreConfigFile.h"
%ignore Ogre::Log::Stream; // not useful in bindings
%ignore Ogre::Log::stream;
%feature("director") Ogre::LogListener;
%ignore Ogre::Log::setLogDetail;
%include "OgreLog.h"
%ignore Ogre::LogManager::stream; // not useful in bindings
%ignore Ogre::LogManager::setLogDetail;
%include "OgreLogManager.h"
#ifdef SWIGJAVA
// conflicts with SWIG interal func
%ignore Ogre::MemoryDataStream::MemoryDataStream(size_t, bool);
%ignore Ogre::AtomAbstractNode::getValue;
#endif
SHARED_PTR(DataStream);
%ignore Ogre::MemoryDataStream::MemoryDataStream(DataStream&, bool = true, bool = false);
%ignore Ogre::MemoryDataStream::MemoryDataStream(const String&, DataStream&, bool = true, bool = false);
SHARED_PTR(MemoryDataStream);
SHARED_PTR(FileStreamDataStream);
SHARED_PTR(FileHandleDataStream);
%include "OgreDataStream.h"
%include "OgreArchive.h"
%include "OgreFactoryObj.h"
// %template(FactoryObjArchive) Ogre::FactoryObj<Ogre::Archive>;
%include "OgreArchiveFactory.h"
%ignore Ogre::ZipArchiveFactory; // private
%include "OgreZip.h"
%ignore Ogre::ArchiveManager::getArchiveIterator;
%include "OgreArchiveManager.h"
%include "OgreCodec.h"
%include "OgreSerializer.h"
%include "OgreScriptLoader.h"
// Listeners
%feature("director") Ogre::FrameListener;
%include "OgreFrameListener.h"
%feature("director") Ogre::LodListener;
%include "OgreLodListener.h"
%feature("director") Ogre::RenderObjectListener;
%include "OgreRenderObjectListener.h"
%feature("director") Ogre::RenderQueueListener;
%include "OgreRenderQueueListener.h"
%feature("director") Ogre::RenderTargetListener;
%include "OgreRenderTargetListener.h"
%feature("director") Ogre::MeshSerializerListener;
%feature("director") Ogre::ResourceLoadingListener;
%feature("director") Ogre::ShadowTextureListener;
// More Data Types
%ignore Ogre::ColourValue::getHSB; // deprecated
%include "OgreColourValue.h"
ADD_REPR(ColourValue)
%ignore Ogre::PixelUtil::unpackColour(ColourValue*, PixelFormat, const void*);
%include "OgrePixelFormat.h"
#ifdef SWIGCSHARP
%extend Ogre::PixelBox
{
    void* getData() { return $self->data; }
}
#endif
%include "OgreBlendMode.h"
%include "OgreRay.h"
%template(SceneQueryMovableObjectPair) std::pair<Ogre::MovableObject*, Ogre::MovableObject*>;
#ifndef SWIGJAVA // older std_list.i clashes with JDK 21 List.removeFirst
%template(SceneQueryMovableIntersectionList) std::list<std::pair<Ogre::MovableObject*, Ogre::MovableObject*> >;
#endif
%include "OgreSceneQuery.h"
%template(RaySceneQueryResult) std::vector<Ogre::RaySceneQueryResultEntry>;
#ifdef SWIGPYTHON
%template(SceneQueryResultMovableList) std::list<Ogre::MovableObject*>;
#endif

%ignore *::convertColourValue; // deprecated

%include "OgreNameGenerator.h"
%include "OgreController.h"
%ignore Ogre::GpuProgramParameters::hasPassIterationNumber; // deprecated
%ignore Ogre::GpuProgramParameters::getPassIterationNumberIndex; // deprecated
%ignore Ogre::GpuProgramParameters::setConstantFromTime;
%ignore Ogre::GpuProgramParameters::getConstantDefinitionIterator;
%ignore Ogre::GpuSharedParameters::getConstantDefinitionIterator;
%template(GpuConstantDefinitionMap) std::map<std::string, Ogre::GpuConstantDefinition>;
SHARED_PTR(GpuProgramParameters);
SHARED_PTR(GpuSharedParameters);
namespace Ogre { struct GpuLogicalIndexUse; class GpuSharedParametersUsage; }
%template(ConstantList) std::vector<Ogre::uchar>;
%template(GpuLogicalIndexUseMap) std::map<size_t, Ogre::GpuLogicalIndexUse>;
%ignore std::vector<Ogre::GpuSharedParametersUsage>::resize; // non default constructible
%ignore std::vector<Ogre::GpuSharedParametersUsage>::vector(size_type);
%template(GpuSharedParamUsageList) std::vector<Ogre::GpuSharedParametersUsage>;
%template(GpuConstantDefinitionPair) std::pair<std::string, Ogre::GpuConstantDefinition>;
%template(GpuConstantDefinitionList) std::vector<std::pair<std::string, Ogre::GpuConstantDefinition> >;
%include "OgreGpuProgramParams.h"
%template(setNamedConstant) Ogre::GpuSharedParameters::setNamedConstant<float>;
%template(setNamedConstant) Ogre::GpuSharedParameters::setNamedConstant<int>;
%template(setNamedConstant) Ogre::GpuSharedParameters::setNamedConstant<Ogre::uint>;
%template(setNamedConstant) Ogre::GpuSharedParameters::setNamedConstant<2, Ogre::Real>;
%template(setNamedConstant) Ogre::GpuSharedParameters::setNamedConstant<3, Ogre::Real>;
%template(setNamedConstant) Ogre::GpuSharedParameters::setNamedConstant<4, Ogre::Real>;
%ignore Ogre::Image::getFileExtFromMagic;
#if defined(SWIGJAVA) || defined(SWIGCSHARP)
// the passed in buffer belongs to the caller, so the Image must only borrow it
%ignore Ogre::Image::Image(PixelFormat, uint32, uint32, uint32, uchar*, bool);
%ignore Ogre::Image::Image(PixelFormat, uint32, uint32, uint32, uchar*);
#endif
%include "OgreImage.h"
#if defined(SWIGJAVA) || defined(SWIGCSHARP)
%extend Ogre::Image {
    Image(Ogre::PixelFormat format, Ogre::uint32 width, Ogre::uint32 height, Ogre::uint32 depth, void* buffer)
    {
        return new Ogre::Image(format, width, height, depth, (Ogre::uchar*)buffer, false);
    }
}
#endif
%include "OgreBillboard.h"
%ignore Ogre::Particle::hasOwnDimensions ; // deprecated
%include "OgreParticle.h"
%apply unsigned int* OUTPUT { unsigned int* result };
%ignore Ogre::HardwareOcclusionQuery::getLastQuerysPixelcount; // deprecated
%include "OgreHardwareOcclusionQuery.h"
SHARED_PTR(HardwareBuffer);
%include "OgreHardwareBuffer.h"

#ifdef SWIGPYTHON
%ignore std::vector<Ogre::ParameterDef>::resize; // non default constructible
%ignore std::vector<Ogre::ParameterDef>::vector;
%template(ParameterList) std::vector<Ogre::ParameterDef>;
#endif
SHARED_PTR(StringInterface);
%include "OgreStringInterface.h"
    SHARED_PTR(ParticleAffector);
    %include "OgreParticleAffector.h"
        %include "OgreParticleAffectorFactory.h"
//    SHARED_PTR(ParticleEmitter);
    %include "OgreParticleEmitter.h"
        %include "OgreParticleEmitterFactory.h"
    SHARED_PTR(Resource);
    %include "OgreResource.h"
        SHARED_PTR(Texture);
        %ignore Ogre::Texture::setTreatLuminanceAsAlpha;

        #ifdef SWIGCSHARP
        // correct out IntPtr for void* pData output parameter
        %typemap(imtype, out="global::System.IntPtr") void *pData "out global::System.IntPtr"
        %typemap(cstype, out="$csclassname") void *pData "out global::System.IntPtr"
        %typemap(csin) void *pData "out $csinput"
        %typecheck(SWIG_TYPECHECK_INT64_PTR) void *pData ""
        #endif

        %template(ConstImagePtrList) std::vector<const Ogre::Image*>;
        %template(TextureList) std::vector<Ogre::TexturePtr>;
        %include "OgreTexture.h"
        SHARED_PTR(GpuProgram);
        %ignore Ogre::GpuProgram::setAdjacencyInfoRequired;
        %include "OgreGpuProgram.h"
            SHARED_PTR(HighLevelGpuProgram);
            %include "OgreHighLevelGpuProgram.h"
%template(StringSet) std::set<std::string>;
%include "OgreRenderSystemCapabilities.h"
%ignore getPropertyName;
%template(BoolStringPair) std::pair<bool, std::string>;
%include "OgreScriptCompiler.h"
%ignore Ogre::TextureUnitState::setCubicTexture;
%ignore Ogre::TextureUnitState::setCubicTextureName;
%ignore Ogre::TextureUnitState::isCubic;
%ignore Ogre::TextureUnitState::is3D;
%ignore Ogre::TextureUnitState::setBindingType;
%ignore Ogre::TextureUnitState::getBindingType;
%ignore Ogre::TextureUnitState::setIsAlpha;
%ignore Ogre::TextureUnitState::setTextureNameAlias;
%ignore Ogre::TextureUnitState::getTextureNameAlias;
%ignore Ogre::TextureUnitState::setAnimatedTextureName( const String* const, size_t, Real = 0 );
%template(UIntPair) std::pair<Ogre::uint32, Ogre::uint32>;
%template(UIntList) std::vector<Ogre::uint32>;
%include "OgreTextureUnitState.h"
%template(ControllerFloat) Ogre::Controller<float>;
SHARED_PTR_NONE(Ogre::ControllerValue<float>)
SHARED_PTR_NONE(Ogre::ControllerFunction<float>)
%template(ControllerValueFloatPtr) Ogre::SharedPtr<Ogre::ControllerValue<float> >;
%template(ControllerFunctionPtr) Ogre::SharedPtr<Ogre::ControllerFunction<float> >;
%include "OgreControllerManager.h"
%include "OgrePredefinedControllers.h"
SHARED_PTR(Compositor);
%ignore Ogre::Compositor::getTechniqueIterator;
%ignore Ogre::Compositor::getSupportedTechniqueIterator;
%include "OgreCompositor.h"
%ignore Ogre::CompositionTechnique::getNumTextureDefinitions;
%ignore Ogre::CompositionTechnique::getTextureDefinitionIterator;
%ignore Ogre::CompositionTechnique::getTargetPass;
%ignore Ogre::CompositionTechnique::getNumTargetPasses;
%ignore Ogre::CompositionTechnique::getTargetPassIterator;
%template(CompositionTargetPassList) std::vector<Ogre::CompositionTargetPass*>;
%include "OgreCompositionTechnique.h"
%ignore Ogre::CompositionTargetPass::getPass;
%ignore Ogre::CompositionTargetPass::getNumPasses;
%ignore Ogre::CompositionTargetPass::getPassIterator;
%template(CompositionPassList) std::vector<Ogre::CompositionPass*>;
%include "OgreCompositionTargetPass.h"
SHARED_PTR(HardwareVertexBuffer);
#ifdef SWIGPYTHON
%template(VertexElementList) std::list<Ogre::VertexElement>;
#endif
%ignore Ogre::VertexElement::getBestColourVertexElementType;
%template(VertexBufferBindingMap) std::map<unsigned short, Ogre::SharedPtr<Ogre::HardwareVertexBuffer> >; // not the typedef: breaks Java iterators
%template(BindingIndexMap) std::map<unsigned short, unsigned short>;
%include "OgreHardwareVertexBuffer.h"
SHARED_PTR(HardwareIndexBuffer);
%include "OgreHardwareIndexBuffer.h"
SHARED_PTR(HardwarePixelBuffer);
#ifdef SWIGJAVA
%ignore Ogre::HardwarePixelBuffer::lock;  // duplicate definition
#endif
%include "OgreHardwarePixelBuffer.h"
%ignore Ogre::HardwareBufferManagerBase::_forceReleaseBufferCopies(HardwareVertexBuffer* sourceBuffer);
%include "OgreHardwareBufferManager.h"
%include "OgreDefaultHardwareBufferManager.h"
// Caller-owned clones
%newobject Ogre::VertexData::clone;
%newobject Ogre::IndexData::clone;
%newobject Ogre::Pose::clone;
%newobject Ogre::Animation::clone;
%include "OgreVertexIndexData.h"
// managers
%ignore Ogre::ResourceGroupManager::openResource(const String&, const String&, bool, Resource*) const;
%ignore Ogre::ResourceGroupManager::openResource(const String&, const String&, bool) const;
%ignore Ogre::ResourceGroupManager::getResourceManagerIterator;
#ifndef SWIGJAVA // older std_list.i clashes with JDK 21 List.removeFirst
%template(DataStreamList) std::list<Ogre::SharedPtr<Ogre::DataStream> >; // not the typedef: breaks Java iterators
#endif
PTR_TRAITS(Ogre::ResourceManager)
%template(ResourceManagerMap) std::map<std::string, Ogre::ResourceManager*>;

%include "OgreResourceGroupManager.h"
#if SWIG_VERSION < 0x030012 || defined(SWIGJAVA)
// conflicts with overloaded versions (GpuProgram, Texture)
%ignore Ogre::ResourceManager::getResourceByName;
%ignore Ogre::ResourceManager::createOrRetrieve;
%ignore Ogre::ResourceManager::prepare;
%ignore Ogre::ResourceManager::load;
#endif
%ignore Ogre::ResourceManager::getResourceIterator;
%template(ResourceCreateOrRetrieveResult) std::pair<Ogre::ResourcePtr, bool>;
%include "OgreResourceManager.h"
    // ambiguity as enums are just ints
    %ignore Ogre::TextureManager::createManual(const String&, const String&,TextureType,uint,uint,int,PixelFormat,int);
    %ignore Ogre::TextureManager::createManual(const String&, const String&,TextureType,uint,uint,int,PixelFormat);
    %ignore Ogre::TextureManager::load(const String&, const String&,TextureType,int,float,bool,PixelFormat=PF_UNKNOWN,bool=false);
    %include "OgreTextureManager.h"
    %ignore Ogre::GpuProgramManager::getByName(const String&, const String&,bool) const;
    %include "OgreGpuProgramManager.h"
    %include "OgreHighLevelGpuProgramManager.h"
SHARED_PTR(AnimableValue);
%include "OgreAnimable.h"
// animations
%ignore Ogre::VertexPoseKeyFrame::getPoseReferenceIterator;
%include "OgreKeyFrame.h"
%ignore Ogre::Pose::getNormalsIterator;
%ignore Ogre::Pose::getVertexOffsetIterator;
#ifndef SWIGJAVA // Java std_map iterator typemaps fail for this one
%template(VertexOffsetMap) std::map<Ogre::uint32, Ogre::Vector3>;
#endif
%include "OgrePose.h"
%include "OgreAnimationTrack.h"
%ignore Ogre::AnimationStateSet::getAnimationStateIterator;
%ignore Ogre::AnimationStateSet::getEnabledAnimationStateIterator;
#ifndef SWIGJAVA // older std_list.i clashes with JDK 21 List.removeFirst
%template(EnabledAnimationStateList) std::list<Ogre::AnimationState*>;
#endif
%include "OgreAnimationState.h"

#ifdef SWIGPYTHON
%{
    // this is a workaround for the following maps with swig 3.0.12
    // AnimationState and Camera traits come from the list/vector templates
    namespace swig {
    template<> struct traits<Ogre::StaticGeometry> {
        typedef pointer_category category;
        static const char* type_name() { return "Ogre::StaticGeometry"; }
    };
    }
%}
#endif
%template(AnimationStateMap) std::map<std::string, Ogre::AnimationState*>;
%ignore Ogre::Animation::getVertexTrackIterator;
%ignore Ogre::Animation::getNodeTrackIterator;
%ignore Ogre::Animation::getNumericTrackIterator;
PTR_TRAITS(Ogre::Animation)
PTR_TRAITS(Ogre::NodeAnimationTrack)
PTR_TRAITS(Ogre::NumericAnimationTrack)
PTR_TRAITS(Ogre::VertexAnimationTrack)
%template(AnimationList) std::map<std::string, Ogre::Animation*>;
%template(NodeTrackList) std::map<unsigned short, Ogre::NodeAnimationTrack*>;
%template(NumericTrackList) std::map<unsigned short, Ogre::NumericAnimationTrack*>;
%template(VertexTrackList) std::map<unsigned short, Ogre::VertexAnimationTrack*>;
%template(TrackHandleList) std::set<unsigned short>;
%include "OgreAnimation.h"
SHARED_PTR(Skeleton);
// deprecated
%ignore Ogre::Skeleton::getRootBone;
%ignore Ogre::Skeleton::getRootBoneIterator;
%ignore Ogre::Skeleton::getBoneIterator;
%ignore Ogre::Skeleton::getLinkedSkeletonAnimationSourceIterator;
%template(BoneList) std::vector<Ogre::Bone*>;
namespace Ogre { struct LinkedSkeletonAnimationSource; }
%ignore std::vector<Ogre::LinkedSkeletonAnimationSource>::resize; // non default constructible
%ignore std::vector<Ogre::LinkedSkeletonAnimationSource>::vector(size_type);
%template(LinkedSkeletonAnimSourceList) std::vector<Ogre::LinkedSkeletonAnimationSource>;
%include "OgreSkeleton.h"
    %ignore Ogre::SkeletonInstance::getLinkedSkeletonAnimationSourceIterator;
    SHARED_PTR(SkeletonInstance);
    %include "OgreSkeletonInstance.h"
%include "OgreSkeletonManager.h"
%include "OgreSkeletonSerializer.h"
%include "OgreRenderQueue.h"
%include "OgreRenderOperation.h"
%ignore Ogre::Material::getLodValueIterator;
%ignore Ogre::Material::getUserLodValueIterator;
%ignore Ogre::Material::getSupportedTechniqueIterator;
%ignore Ogre::Material::getTechniqueIterator;
%ignore Ogre::Material::getSupportedTechnique;
%ignore Ogre::Material::getNumSupportedTechniques;
%ignore Ogre::Material::clone(const String&, bool) const;
%ignore Ogre::Material::clone(const String&, bool, const String&) const;
SHARED_PTR(Material);
%template(TechniqueList) std::vector<Ogre::Technique*>;
%include "OgreMaterial.h"
%ignore Ogre::RenderSystem::_setSceneBlending;
%ignore Ogre::RenderSystem::_setSeparateSceneBlending;
%ignore Ogre::RenderSystem::_setColourBufferWriteEnabled;
%ignore Ogre::RenderSystem::_setFog;
%ignore Ogre::RenderSystem::_setWorldMatrix;
%ignore Ogre::RenderSystem::_setViewMatrix;
%ignore Ogre::RenderSystem::_setProjectionMatrix;
%ignore Ogre::RenderSystem::getRenderTargetIterator;
%ignore Ogre::RenderSystem::getColourVertexElementType;
%ignore Ogre::RenderSystem::setStencilCheckEnabled;
%ignore Ogre::RenderSystem::setStencilBufferParams;
%ignore Ogre::RenderSystem::setGlobalInstanceCount;
%ignore Ogre::RenderSystem::getGlobalInstanceCount;
%ignore Ogre::RenderSystem::setGlobalInstanceVertexDeclaration;
%ignore Ogre::RenderSystem::getGlobalInstanceVertexDeclaration;
%ignore Ogre::RenderSystem::setGlobalInstanceVertexBuffer;
%ignore Ogre::RenderSystem::getGlobalInstanceVertexBuffer;
%ignore Ogre::RenderSystem::setScissorTest(bool, uint32, uint32 = 0, uint32 = 800, uint32 = 600);
%include "OgreRenderSystem.h"
PTR_TRAITS(Ogre::Texture)
%template(UniqueTextureSet) std::set<Ogre::Texture*>;
%include "OgreCompositorManager.h"
%include "OgreCompositorLogic.h"
#ifdef SWIGJAVA
%ignore Ogre::CompositorInstance::Listener; // issue with converting shared_ptr<Material>
#endif
%include "OgreCompositorInstance.h"
%include "OgreCompositionPass.h"
%include "OgreMaterialSerializer.h"
%include "OgreUserObjectBindings.h"
%rename(MaterialManager_Listener) Ogre::MaterialManager::Listener;
%include "OgreMaterialManager.h"
%include "OgreRenderable.h"
%ignore Ogre::ShadowCaster::getShadowVolumeRenderableIterator;
%template(ShadowRenderableList) std::vector<Ogre::ShadowRenderable*>;
%include "OgreShadowCaster.h"
%extend Ogre::MovableObject {
  Entity* castEntity()
  {
    return dynamic_cast<Ogre::Entity*>($self);
  }
  StringInterface* castStringInterface()
  {
    return dynamic_cast<Ogre::StringInterface*>($self);
  }
}
%extend Ogre::Node {
  SceneNode* castSceneNode()
  {
    return dynamic_cast<Ogre::SceneNode*>($self);
  }
}
%include "OgreMovableObject.h"
    %feature("flatnested") Ogre::BillboardChain::Element;
    %rename(BillboardChain_Element) Ogre::BillboardChain::Element;
    %include "OgreBillboardChain.h"
        %ignore Ogre::RibbonTrail::getNodeIterator;
        %include "OgreRibbonTrail.h"
    %ignore Ogre::BillboardSet::setTextureCoords(const FloatRect*, uint16);
    %template(TextureCoordSets) std::vector<Ogre::FloatRect>;
    %include "OgreBillboardSet.h"
    %include "OgreMovablePlane.h"
    %ignore Ogre::Light::setPosition;
    %ignore Ogre::Light::getPosition;
    %ignore Ogre::Light::getDirection;
    %ignore Ogre::Light::_deriveShadowFarClipDistance(const Camera*) const;
    %include "OgreLight.h"
    %ignore Ogre::Node::getChildIterator;
    %template(NodeList) std::vector<Ogre::Node*>;
    %include "OgreNode.h"
        %include "OgreBone.h"
        %include "OgreTagPoint.h"
        %ignore Ogre::SceneNode::getAttachedObjectIterator;
        %template(MovableObjectList) std::vector<Ogre::MovableObject*>;
        %include "OgreSceneNode.h"
    SHARED_PTR(ShadowCameraSetup);
    SHARED_PTR(DefaultShadowCameraSetup);
    %include "OgreShadowCameraSetup.h"
        SHARED_PTR(FocusedShadowCameraSetup);
        %include "OgreShadowCameraSetupFocused.h"
        SHARED_PTR(LiSPSMShadowCameraSetup);
        %include "OgreShadowCameraSetupLiSPSM.h"
        SHARED_PTR(PlaneOptimalShadowCameraSetup);
        %include "OgreShadowCameraSetupPlaneOptimal.h"
        SHARED_PTR(PSSMShadowCameraSetup);
        %include "OgreShadowCameraSetupPSSM.h"
            %template(SplitPointList) std::vector<Ogre::Real>;
    %ignore Ogre::Frustum::getFrustumExtents(Real&, Real& ,Real& ,Real&) const;
    %include "OgreFrustum.h"
        %ignore Ogre::Camera::setPosition;
        %ignore Ogre::Camera::getPosition;
        %ignore Ogre::Camera::setDirection;
        %ignore Ogre::Camera::getDirection;
        %ignore Ogre::Camera::setOrientation;
        %ignore Ogre::Camera::getOrientation;
        %ignore Ogre::Camera::rotate;
        %ignore Ogre::Camera::getUp;
        %ignore Ogre::Camera::getRight;
        %ignore Ogre::Camera::lookAt;
        %ignore Ogre::Camera::roll;
        %ignore Ogre::Camera::yaw;
        %ignore Ogre::Camera::pitch;
        %ignore Ogre::Camera::setFixedYawAxis;
        %ignore Ogre::Camera::setAutoTracking;
        %ignore Ogre::Camera::move;
        %ignore Ogre::Camera::moveRelative;
        %ignore Ogre::Camera::_renderScene(Viewport*, bool);
        %include "OgreCamera.h"
        ADD_REPR(Camera)
    %include "OgreManualObject.h"
    %template(SubEntityList) std::vector<Ogre::SubEntity*>;
    PTR_TRAITS(Ogre::Entity)
%template(EntitySet) std::set<Ogre::Entity*>;
#ifdef SWIGPYTHON
    // SceneManager owns the Entity. Let -builtin free the Python wrapper.
    %unrefobject Ogre::Entity { }
#endif
    %include "OgreEntity.h"
    %ignore Ogre::SubEntity::getAttachedObjectIterator;
    %ignore Ogre::SubEntity::setIndexDataStartIndex;
    %ignore Ogre::SubEntity::getIndexDataStartIndex;
    %ignore Ogre::SubEntity::setIndexDataEndIndex;
    %ignore Ogre::SubEntity::getIndexDataEndIndex;
#ifdef SWIGPYTHON
    // Entity owns its SubEntities. With a private destructor, SWIG -builtin
    // otherwise uses BadDealloc, which leaks even non-owning Python wrappers.
    %unrefobject Ogre::SubEntity { }
#endif
    %include "OgreSubEntity.h"
    %ignore Ogre::ParticleSystemRenderer::_createVisualData;
    %ignore Ogre::ParticleSystemRenderer::_destroyVisualData;
    %template(ParticleList) std::vector<Ogre::Particle*>;
    %include "OgreParticleSystemRenderer.h"
    SHARED_PTR(ParticleSystem);
    %ignore Ogre::ParticleSystem::_getIterator;
    %include "OgreParticleSystem.h"
    %template(InstancedEntityVec) std::vector<Ogre::InstancedEntity*>;
    %include "OgreInstancedEntity.h"
    %include "OgreInstanceBatch.h"
    %ignore Ogre::SimpleRenderable::setMaterial(const String&);
    %include "OgreSimpleRenderable.h"
        %include "OgreRectangle2D.h"
        %include "OgreWireBoundingBox.h"
%ignore Ogre::ParticleSystemManager::getTemplateIterator;
%ignore Ogre::ParticleSystemManager::getEmitterFactoryIterator;
%ignore Ogre::ParticleSystemManager::getAffectorFactoryIterator;
%ignore Ogre::ParticleSystemManager::getRendererFactoryIterator;
%include "OgreParticleSystemManager.h"
%ignore Ogre::InstanceManager::getInstanceBatchIterator;
%ignore Ogre::InstanceManager::getInstanceBatchMapIterator;
%include "OgreInstanceManager.h" 
%include "OgreVertexBoneAssignment.h"
#ifdef SWIGPYTHON
%template(VertexBoneAssignmentList) std::multimap<size_t, Ogre::VertexBoneAssignment>;
#endif
// deprecated
%ignore Ogre::Mesh::getSubMeshIterator;
%ignore Ogre::Mesh::getPoseCount;
%ignore Ogre::Mesh::getPose;
%ignore Ogre::Mesh::getPoseIterator;
%ignore Ogre::Mesh::getBoneAssignmentIterator;
%template(PoseList) std::vector<Ogre::Pose*>;
%template(SubMeshList) std::vector<Ogre::SubMesh*>;
#if !defined(SWIGCSHARP) || SWIG_VERSION >= 0x040200
%template(SubMeshNameMap) std::unordered_map<std::string, unsigned short>;
#endif
%apply unsigned short& OUTPUT { unsigned short& outSourceCoordSet, unsigned short& outIndex };
SHARED_PTR(Mesh);
%ignore Ogre::Mesh::buildTangentVectors(VertexElementSemantic,unsigned short=0,unsigned short=0,bool=false,bool=false,bool=false);
%ignore Ogre::Mesh::suggestTangentVectorBuildParams(VertexElementSemantic,unsigned short&,unsigned short&);
%include "OgreMesh.h"
%ignore Ogre::SubMesh::getBoneAssignmentIterator;
%template(LODFaceList) std::vector<Ogre::IndexData*>;
%include "OgreSubMesh.h"
%ignore Ogre::StaticGeometry::getRegionIterator;
%ignore Ogre::StaticGeometry::Region::getLODIterator;
%ignore Ogre::StaticGeometry::MaterialBucket::getGeometryIterator;
%ignore Ogre::StaticGeometry::LODBucket::getMaterialIterator;
#ifdef SWIGPYTHON
%{
    // this is a workaround for the following map
    namespace swig {
    template<> struct traits<Ogre::StaticGeometry::Region> {
        typedef pointer_category category;
        static const char* type_name() { return "Ogre::StaticGeometry::Region"; }
    };
    }
%}
#endif
#ifndef SWIGJAVA
%template(RegionMap) std::map<uint32_t, Ogre::StaticGeometry::Region*>;
#endif
#ifdef SWIGPYTHON
%{
    // this is a workaround for the following map
    namespace swig {
    template<> struct traits<Ogre::StaticGeometry::MaterialBucket> {
        typedef pointer_category category;
        static const char* type_name() { return "Ogre::StaticGeometry::MaterialBucket"; }
    };
    }
%}
#endif
%template(MaterialBucketMap) std::map<std::string, Ogre::StaticGeometry::MaterialBucket*>;
%template(LODBucketList) std::vector<Ogre::StaticGeometry::LODBucket*>;
%template(GeometryBucketList) std::vector<Ogre::StaticGeometry::GeometryBucket*>;
%include "OgreStaticGeometry.h"
%include "OgrePatchSurface.h"
    SHARED_PTR(PatchMesh);
    %include "OgrePatchMesh.h"
%include "OgreMeshSerializer.h"
%include "OgreMeshManager.h"
%template(MeshLodUsageList) std::vector<Ogre::MeshLodUsage>;
%include "OgreLodStrategy.h"
%include "OgrePixelCountLodStrategy.h"
%include "OgreDistanceLodStrategy.h"
%ignore Ogre::LodStrategyManager::getIterator;
%include "OgreLodStrategyManager.h"
%ignore Ogre::Pass::getTextureUnitStateIterator; // deprecated
%template(TextureUnitStateList) std::vector<Ogre::TextureUnitState*>;
%template(PassSet) std::set<Ogre::Pass*>;
%include "OgrePass.h"
    %ignore Ogre::Technique::getGPUVendorRuleIterator;
    %ignore Ogre::Technique::getGPUDeviceNameRuleIterator;
    %ignore Ogre::Technique::getIlluminationPassIterator;
    %ignore Ogre::Technique::getPassIterator();
    %template(PassList) std::vector<Ogre::Pass*>;
    %template(IlluminationPassList) std::vector<Ogre::IlluminationPass*>;
    %include "OgreTechnique.h"
%ignore Ogre::RenderTarget::copyContentsToMemory(const PixelBox&);
%ignore Ogre::RenderTarget::copyContentsToMemory(const PixelBox&, FrameBuffer); // deprecated
%feature("flatnested") Ogre::RenderTarget::FrameStats;
%include "OgreRenderTarget.h"
#ifdef __ANDROID__
    %ignore Ogre::RenderWindow::_notifySurfaceCreated(void*);
    %ignore Ogre::RenderWindow::_notifySurfaceCreated(void*, void*);
    %extend Ogre::RenderWindow {
        void _notifySurfaceCreated(jobject surface) {
            ANativeWindow* nativeWnd = ANativeWindow_fromSurface(OgreJNIGetEnv(), surface);
            $self->_notifySurfaceCreated(nativeWnd, NULL);
        }
    }
#endif
    %include "OgreRenderWindow.h"
    %template(BoundSurfaceList) std::vector<Ogre::RenderTexture*>;
    %include "OgreRenderTexture.h"
%ignore Ogre::Viewport::getActualDimensions(int&, int& ,int& ,int&) const;
%include "OgreViewport.h"
%ignore Ogre::CompositorChain::getNumCompositors;
%ignore Ogre::CompositorChain::getCompositor(size_t) const;
%ignore Ogre::CompositorChain::getCompositors;
%template(CompositorInstanceList) std::vector<Ogre::CompositorInstance*>;
%include "OgreCompositorChain.h"
%ignore Ogre::RenderQueueGroup::getIterator;
%template(RenderableList) std::vector<Ogre::Renderable*>;
PTR_TRAITS(Ogre::RenderPriorityGroup)
%template(PriorityMap) std::map<unsigned short, Ogre::RenderPriorityGroup*>;
%include "OgreRenderQueueSortingGrouping.h"
%ignore Ogre::SceneManager::getCameraIterator; // deprecated
%ignore Ogre::SceneManager::getAnimationIterator;
%ignore Ogre::SceneManager::getAnimationStateIterator;
%ignore Ogre::SceneManager::getMovableObjectIterator;
%ignore Ogre::SceneManager::getShadowTextureCount;
%ignore Ogre::SceneManager::getShadowTextureConfigIterator;
%ignore Ogre::SceneManager::getShadowCasterBoundsInfo;
%ignore Ogre::SceneManager::getSkyDomeGenParameters;
%ignore Ogre::SceneManager::getSkyDomeNode;
%ignore Ogre::SceneManager::isSkyDomeEnabled;
%ignore Ogre::SceneManager::setSkyDomeEnabled;
%ignore Ogre::SceneManager::getSkyBoxGenParameters;
%ignore Ogre::SceneManager::getSkyBoxNode;
%ignore Ogre::SceneManager::isSkyBoxEnabled;
%ignore Ogre::SceneManager::setSkyBoxEnabled;
%ignore Ogre::SceneManager::getSkyPlaneGenParameters;
%ignore Ogre::SceneManager::getSkyPlaneNode;
%ignore Ogre::SceneManager::isSkyPlaneEnabled;
%ignore Ogre::SceneManager::setSkyPlaneEnabled;
%newobject Ogre::SceneManager::createRayQuery(const Ray&, uint32 mask);
%newobject Ogre::SceneManager::createRayQuery(const Ray&);
%rename(SceneManager_Listener) Ogre::SceneManager::Listener;
%template(MovableObjectMap) std::map<std::string, Ogre::MovableObject*>;
%template(StaticGeometryMap) std::map<std::string, Ogre::StaticGeometry*>;
%template(ConstCameraList) std::vector<const Ogre::Camera*>;
%template(CameraMap) std::map<std::string, Ogre::Camera*>;
namespace Ogre { struct ShadowTextureConfig; }
%template(ShadowTextureConfigList) std::vector<Ogre::ShadowTextureConfig>;
%include "OgreSceneManager.h"
%include "OgreDefaultDebugDrawer.h"
%include "OgreConfigDialog.h"
%template(RenderSystemList) std::vector<Ogre::RenderSystem*>;
%ignore Ogre::Root::createSceneManager(uint16);
%ignore Ogre::Root::createSceneManager(uint16, const String&);
%ignore Ogre::Root::getMovableObjectFactoryIterator;
#ifdef SWIGPYTHON
%{
class ThreadAllowFrameListener : public Ogre::FrameListener {
    PyThreadState* _save = 0;
public:
    bool frameRenderingQueued(const Ogre::FrameEvent& evt)
    {
        if(!_save)
            _save = PyEval_SaveThread();
        return true;
    }
    bool frameEnded(const Ogre::FrameEvent& evt)
    {
        if(_save) {
            PyEval_RestoreThread(_save);
            _save = 0;
        }
        return true;
    }
};
%}
%extend Ogre::Root {
    void allowPyThread()
    {
        static ThreadAllowFrameListener listener;
        $self->addFrameListener(&listener);
    }
}
#endif
PTR_TRAITS(Ogre::SceneManager)
PTR_TRAITS(Ogre::MovableObjectFactory)
%template(SceneManagerInstanceMap) std::map<std::string, Ogre::SceneManager*>;
%template(MovableObjectFactoryMap) std::map<std::string, Ogre::MovableObjectFactory*>;
%include "OgreRoot.h"
// dont wrap: not useful in high level languages
// %include "OgreTimer.h"
// %include "OgreString.h"
// %include "OgreStringConverter.h"
// %include "OgreProfiler.h"
