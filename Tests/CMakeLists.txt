#-------------------------------------------------------------------
# This file is part of the CMake build system for OGRE
#     (Object-oriented Graphics Rendering Engine)
# For the latest info, see http://www.ogre3d.org/
#
# The contents of this file are placed in the public domain. Feel
# free to make use of it in any way you like.
#-------------------------------------------------------------------

# Configure Tests build
if (OGRE_BUILD_TESTS)
  # enable CTest
  ENABLE_TESTING()
  INCLUDE(CTest)

  set(GTEST_VERSION 1.16.0)
  if(NOT EXISTS ${PROJECT_BINARY_DIR}/googletest-${GTEST_VERSION})
    message(STATUS "Building gtest")
    ogre_download_dependency(GTEST_SOURCE_DIR googletest-${GTEST_VERSION}
        https://github.com/google/googletest/releases/download/v${GTEST_VERSION}/googletest-${GTEST_VERSION}.tar.gz)
    execute_process(COMMAND ${BUILD_COMMAND_COMMON}
        ${GTEST_SOURCE_DIR}
        -Dgtest_force_shared_crt=TRUE
        -DBUILD_GMOCK=FALSE
        # Debug and Release are installed next to each other
        -DCMAKE_DEBUG_POSTFIX=d
        WORKING_DIRECTORY ${GTEST_SOURCE_DIR})
    ogre_build_dependency(${GTEST_SOURCE_DIR})
  endif()
  find_package(GTest REQUIRED CONFIG)
  ogre_map_imported_config(GTest::gtest)
  include_directories(${CMAKE_CURRENT_SOURCE_DIR}/Common/include)

    # unit tests are go!
    include_directories(${CMAKE_CURRENT_SOURCE_DIR}/OgreMain/include)
    
    file(GLOB HEADER_FILES "${CMAKE_CURRENT_SOURCE_DIR}/OgreMain/include/*.h")
    file(GLOB SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/OgreMain/src/*.cpp"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

    if (OGRE_CONFIG_ENABLE_ZIP)
      list(APPEND HEADER_FILES OgreMain/include/ZipArchiveTests.h)
      list(APPEND SOURCE_FILES OgreMain/src/ZipArchiveTests.cpp)
    endif ()

    if (SDL2_FOUND)
      list(APPEND OGRE_LIBRARIES SDL2::SDL2)
      list(APPEND SOURCE_FILES Components/ApplicationContextSDLTests.cpp)
    endif ()

    if (OGRE_BUILD_COMPONENT_PAGING)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgrePaging)
      list(APPEND SOURCE_FILES Components/PageCoreTests.cpp)
    endif ()
    if (OGRE_BUILD_COMPONENT_MESHLODGENERATOR)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgreMeshLodGenerator)
      list(APPEND SOURCE_FILES Components/MeshLodTests.cpp)
    endif ()
    if (OGRE_BUILD_COMPONENT_TERRAIN)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgreTerrain)
      list(APPEND SOURCE_FILES Components/TerrainTests.cpp)
    endif ()
    if (OGRE_BUILD_COMPONENT_PROPERTY)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgreProperty)
      list(APPEND SOURCE_FILES Components/PropertyTests.cpp)
    endif ()
    if (OGRE_BUILD_COMPONENT_OVERLAY)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgreOverlay)
      list(APPEND SOURCE_FILES Components/OverlayTests.cpp)
    endif ()

    if (OGRE_BUILD_COMPONENT_RTSHADERSYSTEM)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgreRTShaderSystem)
      list(APPEND SOURCE_FILES Components/RTShaderSystemTests.cpp)
    endif ()
    
    if (OGRE_BUILD_PLUGIN_ASSIMP)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} Codec_Assimp)
      list(APPEND SOURCE_FILES PlugIns/AssimpTests.cpp)
    endif ()

    if(TARGET OgreGLSupport)
      set(OGRE_LIBRARIES ${OGRE_LIBRARIES} OgreGLSupport)
      list(APPEND SOURCE_FILES RenderSystems/GLSupport/GLSLTests.cpp)
    endif()
    
    if(ANDROID)
        list(APPEND SOURCE_FILES ${ANDROID_NDK}/sources/android/cpufeatures/cpu-features.c)
        list(APPEND OGRE_LIBRARIES EGL log android)
    endif()
    
    if(UNIX)
      add_definitions(-Wno-undef)
    endif()
    add_executable(Test_Ogre ${HEADER_FILES} ${SOURCE_FILES} ${RESOURCE_FILES} )
    ogre_install_target(Test_Ogre "" FALSE)
    target_link_libraries(Test_Ogre OgreBites Codec_STBI ${OGRE_LIBRARIES} GTest::gtest)
    
    add_test(NAME Test_Ogre
        COMMAND $<TARGET_FILE_NAME:Test_Ogre>
        WORKING_DIRECTORY $<TARGET_FILE_DIR:Test_Ogre>)

    if(OGRE_BUILD_COMPONENT_PYTHON)
        add_test(NAME Test_Python_Ogre
            COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Python/ogre_test.py
            WORKING_DIRECTORY $<TARGET_FILE_DIR:Ogre>)
        add_test(NAME Test_Python_EglSrgb
            COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Python/egl_srgb_test.py
            WORKING_DIRECTORY $<TARGET_FILE_DIR:Ogre>)
    endif()

    if(ANDROID)
        set_target_properties(Test_Ogre PROPERTIES LINK_FLAGS -pie)
    endif()
    
    if(APPLE AND NOT APPLE_IOS)
      set_property(TARGET Test_Ogre PROPERTY MACOSX_BUNDLE TRUE)
      set(OGRE_BUILT_FRAMEWORK "$(PLATFORM_NAME)/$(CONFIGURATION)")
      set(OGRE_TEST_CONTENTS_PATH ${PROJECT_BINARY_DIR}/bin/$(CONFIGURATION)/Test_Ogre.app/Contents)
      add_custom_command(TARGET Test_Ogre POST_BUILD
        COMMAND mkdir ARGS -p ${OGRE_TEST_CONTENTS_PATH}/Resources/Media/CustomCapabilities
        COMMAND ditto
        ${PROJECT_SOURCE_DIR}/Tests/Media/CustomCapabilities/* ${OGRE_TEST_CONTENTS_PATH}/Resources/Media/CustomCapabilities
        )

      add_custom_command(TARGET Test_Ogre POST_BUILD
        COMMAND mkdir ARGS -p ${OGRE_TEST_CONTENTS_PATH}/Resources
        COMMAND ln ARGS -s -f ${PROJECT_BINARY_DIR}/bin/plugins.cfg
        ${OGRE_TEST_CONTENTS_PATH}/Resources/
        COMMAND ln ARGS -s -f ${PROJECT_BINARY_DIR}/bin/resources.cfg
        ${OGRE_TEST_CONTENTS_PATH}/Resources/
        COMMAND ln ARGS -s -f ${PROJECT_BINARY_DIR}/bin/samples.cfg
        ${OGRE_TEST_CONTENTS_PATH}/Resources/
        COMMAND ditto
        ${PROJECT_SOURCE_DIR}/Samples/Media/ ${OGRE_TEST_CONTENTS_PATH}/Resources/Media/
        COMMAND ditto
        ${PROJECT_SOURCE_DIR}/Tests/Media/ ${OGRE_TEST_CONTENTS_PATH}/Resources/Media/
        COMMAND ditto
        ${PROJECT_SOURCE_DIR}/Samples/Common/misc/SampleBrowser_OSX.icns ${OGRE_TEST_CONTENTS_PATH}/Resources
        )

      add_custom_command(TARGET Test_Ogre POST_BUILD
        COMMAND mkdir ARGS -p ${OGRE_TEST_CONTENTS_PATH}/Frameworks
        COMMAND ln ARGS -s -f ${PROJECT_BINARY_DIR}/lib/${OGRE_BUILT_FRAMEWORK}/Ogre.framework
        ${OGRE_TEST_CONTENTS_PATH}/Frameworks/
        COMMAND ln ARGS -s -f ${Cg_LIBRARY_REL}
        ${OGRE_TEST_CONTENTS_PATH}/Frameworks/
        )
      add_custom_command(TARGET Test_Ogre POST_BUILD
        COMMAND mkdir ARGS -p ${OGRE_TEST_CONTENTS_PATH}/Plugins)

      set(FRAMEWORKS OgreOverlay
        OgreBites
        OgrePaging
        OgreProperty
        OgreRTShaderSystem
        OgreTerrain
        OgreVolume
        OgreMeshLodGenerator
        Plugin_BSPSceneManager
        Plugin_CgProgramManager
        Plugin_OctreeSceneManager
        Plugin_OctreeZone
        Plugin_ParticleFX
        Plugin_PCZSceneManager
        Plugin_DotScene
        Codec_STBI
        Codec_FreeImage
        RenderSystem_GL
        RenderSystem_GL3Plus
        RenderSystem_Metal
      )
  
      foreach(FWK ${FRAMEWORKS})
        add_custom_command(TARGET Test_Ogre POST_BUILD
          COMMAND ARGS if [ -d ${PROJECT_BINARY_DIR}/lib/${OGRE_BUILT_FRAMEWORK}/${FWK}.framework ]\; then ln -s -f ${PROJECT_BINARY_DIR}/lib/${OGRE_BUILT_FRAMEWORK}/${FWK}.framework ${OGRE_TEST_CONTENTS_PATH}/Frameworks/${FWK}.framework\; fi
        )
      endforeach()
    endif()
    
    add_subdirectory(VisualTests)
endif (OGRE_BUILD_TESTS)

if(OGRE_BUILD_FUZZERS)
  set(LIB_FUZZING_ENGINE "-fsanitize=fuzzer")
  if(DEFINED ENV{LIB_FUZZING_ENGINE})
    set(LIB_FUZZING_ENGINE "$ENV{LIB_FUZZING_ENGINE}")
  endif()
  add_executable(image_fuzz fuzz/image_fuzz.cpp)
  target_link_libraries(image_fuzz OgreMain Codec_STBI ${LIB_FUZZING_ENGINE})
  target_compile_features(image_fuzz PRIVATE cxx_std_17)

  add_executable(stream_fuzz fuzz/stream_fuzz.cpp)
  target_link_libraries(stream_fuzz OgreMain ${LIB_FUZZING_ENGINE})
  target_compile_features(stream_fuzz PRIVATE cxx_std_17)

  add_executable(zip_fuzz fuzz/zip_fuzz.cpp)
  target_link_libraries(zip_fuzz OgreMain ${LIB_FUZZING_ENGINE})
  target_compile_features(zip_fuzz PRIVATE cxx_std_17)

  add_executable(dds_fuzz fuzz/dds_fuzz.cpp)
  target_link_libraries(dds_fuzz OgreMain ${LIB_FUZZING_ENGINE})
  target_compile_features(dds_fuzz PRIVATE cxx_std_17)

  add_executable(ogre_deep_fuzz fuzz/ogre_deep_fuzz.cpp)
  target_link_libraries(ogre_deep_fuzz OgreMain ${LIB_FUZZING_ENGINE})
  target_compile_features(ogre_deep_fuzz PRIVATE cxx_std_17)

  add_executable(script_fuzz fuzz/script_fuzz.cpp)
  target_link_libraries(script_fuzz OgreMain ${LIB_FUZZING_ENGINE})
  target_compile_features(script_fuzz PRIVATE cxx_std_17)
endif ()
