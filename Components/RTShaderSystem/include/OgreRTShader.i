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
// Only ShaderGenerator::destroy() deletes the singleton. Let -builtin free the wrapper.
%unrefobject Ogre::RTShader::ShaderGenerator { }
#endif
%include "OgreShaderGenerator.h"
%include "OgreShaderRenderState.h"
%include "OgreShaderExLayeredBlending.h"
%include "OgreShaderExHardwareSkinning.h"
