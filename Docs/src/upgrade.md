# Upgrade Notes {#Upgrade-Notes}

This table lists changed defaults and behaviour that can affect existing code without causing a
compile error. It covers migrations from Ogre 1.9 or later to the current release.

When upgrading from version X, apply all rows whose `Since` version is newer than X. For API
changes and new features, see the corresponding release notes in `Docs/`. For compile-time options
such as `OGRE_RESOURCEMANAGER_STRICT` and `OGRE_NODELESS_POSITIONING`, see
[Running CMake](@ref running-cmake) in the [Guide to building OGRE](@ref building-ogre).

| Since | Change | Migration / switch |
|---|---|---|
| 1.10 | **Memory allocator**<br>Before: `OGRE_CONFIG_ALLOCATOR=4` (nedmalloc pooling)<br>Now: `OGRE_CONFIG_ALLOCATOR=1` (standard allocator); custom allocator options removed in 1.11 | Use standard `new`/`delete`; remove allocator-specific code |
| 1.10 | **Duplicate resource names**<br>Before: duplicate `(name, group)` creation accepted/ignored<br>Now: throws `ERR_DUPLICATE_ITEM` | Avoid duplicate names; use a `ResourceLoadingListener` if collision handling is required |
| 1.11 | **Resource lookup mode**<br>Before: legacy global search, case-insensitive (`OGRE_RESOURCEMANAGER_STRICT=0`)<br>Now: strict mode `2`: case-sensitive, searches only the requested/default group | `-DOGRE_RESOURCEMANAGER_STRICT=0`, or pass the group/`RGN_AUTODETECT` explicitly (also pass `resourceBeingLoaded` so group ownership is updated) |
| 1.11 | **Resource group visibility**<br>Before: `createResourceGroup(name)` defaults to `inGlobalPool=true`<br>Now: `inGlobalPool=false` by default | `createResourceGroup(name, true)` |
| 1.11 | **Zip resource lookup**<br>Before: case-insensitive with unique-basename fallback<br>Now: case-sensitive without basename fallback under strict mode | Use exact paths, or set `OGRE_RESOURCEMANAGER_STRICT=0` |
| 1.11 | **Script-declared textures**<br>Before: resolved lazily on load<br>Now: placeholder texture created eagerly during material parsing | Use `setTexture(manualTex)`; avoid declaring and manually creating the same name |
| 1.11 | **Mesh vertex/index buffers**<br>Before: shadow buffers enabled by default<br>Now: disabled by default | Pass `true` to `MeshManager::create*`/`load`, or use `setVertexBufferPolicy()` |
| 1.11 | **Default light direction**<br>Before: `Vector3::UNIT_Z` (`+Z`)<br>Now: `Vector3::NEGATIVE_UNIT_Z` (`-Z`) | Set the direction explicitly or attach the light to a `SceneNode` |
| 1.12 | **Component macros**<br>Before: `OGRE_BUILD_*` defines available from main headers<br>Now: moved to `OgreComponents.h` | `#include "OgreComponents.h"` (or `Ogre.h`) |
| 1.12 | **`SubMesh::setMaterialName`**<br>Before: stored name without resolving<br>Now: immediately queries `MaterialManager` | Register a `MeshSerializerListener` for offline import/export without materials |
| 13.0 | **Node-less Light/Camera positioning**<br>Before: enabled<br>Now: disabled | `-DOGRE_NODELESS_POSITIONING=ON`, or attach lights/cameras to a `SceneNode` |
| 13.0 | **`SceneNode::setDirection` default space**<br>Before: `TS_LOCAL`<br>Now: `TS_PARENT` | Pass `TS_LOCAL` explicitly |
| 13.0 | **Shadow texture format**<br>Before: `PF_X8R8G8B8`<br>Now: `PF_BYTE_RGBA` | Pass an explicit format if relying on the old value |
| 13.0 | **`ResourceManager::remove(unknown)`**<br>Before: ignored or asserted<br>Now: throws `ERR_INVALIDPARAMS` under strict mode | Check existence first, or use `OGRE_RESOURCEMANAGER_STRICT=0` |
| 13.4 | **`Mesh::AutoBuildEdgeLists`**<br>Before: `true`<br>Now: `false` | `mesh->setAutoBuildEdgeLists(true)` |
| 14.0 | **Skeleton object-space bones**<br>Before: `false`<br>Now: `true` | `MeshManager::setBonesUseObjectSpace(false)` |
| 14.0 | **Default render queue for transparent renderables**<br>Before: `RENDER_QUEUE_MAIN` (50)<br>Now: `RENDER_QUEUE_TRANSPARENTS` (95) | Use explicit queue groups/priorities if relying on the main queue ordering |
| 14.5 | **Spotlight falloff**<br>Before: `1.0` (linear)<br>Now: `2.0` (quadratic) | Pass `1.0` to `setSpotlightRange()` |
| 14.5 | **Per-renderable lights (14.4)**<br>Before: enabled<br>Now: disabled | `SceneManager::usePerRenderableLights(true)` if relying on 14.4 behaviour |
| 14.6 | **Legacy mesh formats (< v1.8)**<br>Before: enabled<br>Now: disabled | `MeshSerializer::enablePre1_8Formats(true)` before loading legacy meshes (disabled by default for security) |
| 14.6.5 | **Zip entry size limit**<br>Before: no built-in per-entry limit<br>Now: 512 MiB uncompressed default | Override with `OGRE_ZIP_MAX_ENTRY_SIZE` environment variable if needed |

## Other behaviour and embedding changes

These changes are not driven by a single default, but can still compile and fail later at runtime or
visually.

| Since | Change | Migration / switch |
|---|---|---|
| 1.11 | **OgreBites split**<br>Before: `WindowEventUtilities` and `ConfigDialog` were in OgreMain<br>Now: they live in the OgreBites component | Link/include OgreBites, use `ApplicationContextBase`, or provide a platform message pump and config path |
| 1.12 | **`fog_override`**<br>Before: affected fixed-function fog only<br>Now: also affects shader autoparams | Update materials/shaders relying on global fog |
| 1.12 | **`Ogre::any_cast` failure**<br>Before: threw `InvalidParametersException`<br>Now: throws `std::bad_cast` | Catch `std::bad_cast`/`std::exception` |
| 13.0 | **`VET_COLOUR`**<br>Before: could map to BGRA on D3D9<br>Now: alias for `VET_UBYTE4_NORM` | Update custom vertex shaders/channel order |
| 13.0 | **`shadow_*_program_ref`**<br>Before: shadow caster/receiver programs referenced directly<br>Now: API removed; fallback materials are generated on demand | Define `shadow_caster_material` and `shadow_receiver_material` explicitly |
| 13.0 | **RTSS `normal_map`**<br>Before: sampler parameters could be given in `lighting_stage normal_map`<br>Now: extra parameters are interpreted as a sampler reference | Define the sampler reference explicitly |
| 13.0 | **`texture_alias`**<br>Before: alias declarations in material scripts<br>Now: removed; limited script fallback remains | Use script variables: `texture $DiffuseMap` and `set $DiffuseMap ...` |
| 14.0 | **`OgreUnifiedShader.h` samplers**<br>Before: `uniform SAMPLER2D(name, slot)`<br>Now: `SAMPLER2D(name, slot)` already includes `uniform` | Remove `uniform` before sampler declarations |

## Runtime notes

- Since 14.6.5, `ZipArchive` reads entries progressively from disk instead of loading the whole archive into RAM. On 14.6.4 and earlier, large ZIP resource packs can stall startup or exhaust memory; prefer 14.6.5+.
- Start with `OGRE_RESOURCEMANAGER_STRICT=0` as a compatibility baseline, then switch to strict mode and pass groups/`RGN_AUTODETECT` explicitly to catch hidden lookup assumptions.
