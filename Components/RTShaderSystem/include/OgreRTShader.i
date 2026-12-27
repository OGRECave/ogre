%module(package="Ogre") RTShader
%{
/* Includes the header in the wrapper code */
#include "Ogre.h"
#include "OgreRTShaderSystem.h"
%}

%include std_string.i
%include exception.i 
#ifdef SWIGPYTHON
%include std_vector.i
%include std_set.i
#endif
%import "Ogre.i"

#define _OgreRTSSExport

%include "OgreRTShaderConfig.h"
%include "OgreShaderPrerequisites.h"
%include "OgreShaderScriptTranslator.h"
%template(SubRenderStateList) std::vector<Ogre::RTShader::SubRenderState*>;
%template(SubRenderStateSet) std::set<Ogre::RTShader::SubRenderState*>;
%ignore Ogre::SharedPtr<Ogre::RTShader::SubRenderStateAccessor>::operator const shared_ptr<Ogre::RTShader::SubRenderStateAccessor>&;
%template(SubRenderStateAccessorPtr) Ogre::SharedPtr<Ogre::RTShader::SubRenderStateAccessor>;
%include "OgreShaderSubRenderState.h"
%include "OgreShaderProgramWriter.h"
%ignore Ogre::RTShader::ShaderGenerator::getRenderState(const String&, const String&, unsigned short);
%ignore Ogre::RTShader::ShaderGenerator::createShaderBasedTechnique(const String&, const String&, const String&);
%ignore Ogre::RTShader::ShaderGenerator::createShaderBasedTechnique(const String&, const String&, const String&, bool);
%ignore Ogre::RTShader::ShaderGenerator::removeShaderBasedTechnique(const String&, const String&, const String&);
%template(RenderStateCreateOrRetrieveResult) std::pair<Ogre::RTShader::RenderState*, bool>;
#ifdef SWIGPYTHON
// MaterialManager and Material::clone return MaterialPtr. Borrow the material for this call.
%typemap(in) Ogre::Material&, const Ogre::Material& {
    void* ptr = nullptr;
    if (SWIG_IsOK(SWIG_ConvertPtr($input, &ptr, $descriptor(Ogre::Material*), SWIG_POINTER_NO_NULL)))
        $1 = static_cast<Ogre::Material*>(ptr);
    else if (SWIG_IsOK(SWIG_ConvertPtr($input, &ptr, $descriptor(Ogre::MaterialPtr*), SWIG_POINTER_NO_NULL)))
        $1 = static_cast<Ogre::MaterialPtr*>(ptr)->get();
    if (!$1)
        %argument_fail(SWIG_TypeError, "Material or non-empty MaterialPtr", $symname, $argnum);
}
%typecheck(SWIG_TYPECHECK_POINTER) Ogre::Material&, const Ogre::Material& {
    $1 = SWIG_CheckState(SWIG_ConvertPtr($input, 0, $descriptor(Ogre::Material*), SWIG_POINTER_NO_NULL)) ||
         SWIG_CheckState(SWIG_ConvertPtr($input, 0, $descriptor(Ogre::MaterialPtr*), SWIG_POINTER_NO_NULL));
}
// Only ShaderGenerator::destroy() deletes the singleton. Let -builtin free the wrapper.
%unrefobject Ogre::RTShader::ShaderGenerator { }
#endif
%include "OgreShaderGenerator.h"
%include "OgreShaderRenderState.h"
%include "OgreShaderExLayeredBlending.h"
%include "OgreShaderExHardwareSkinning.h"
