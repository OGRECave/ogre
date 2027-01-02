
# License Information


<p>OGRE is released under an <a href="http://www.opensource.org/">open source</a> license, specifically the MIT License.

<p>Under  the <a href="../LICENSE">MIT License</a> you may use Ogre for any purpose you wish, without warranty, and modify it if you require, subject to one condition:</p>
<ol>
    <li>"The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software."</li>
</ol>

In practice this means that whenever you distribute your application, whether as binary or as source code, you must include somewhere in your distribution the text <a href="../LICENSE">in this file</a>. This might be in the printed documentation, as a file on delivered media, or even on the credits / acknowledgements of the runtime application itself; any of those would satisfy the requirement.

The [OGRE Logo](ogre-logo.png) is licenced [CC-BY](https://creativecommons.org/licenses/by/2.0/) [Pierre Fontaine](http://codrer.com/).

# Licenses for 3rd-party libraries used in OGRE

Several 3rd-party libraries are used in OGRE for various purposes, and the licensing details of each are given here.

## Core Dependencies

These are the libraries which the core of OGRE depends on, and are
therefore prerequisites for any use of OGRE. None of these libraries
have been modified from their original distributions, and they are all
licensed under liberal terms. You should read the detail of the
licenses when distributing an application since most require you to
include the license in your documentation. All the license texts are
included in the Docs/licenses folder.

### miniz

<table style="text-align: left; width: 100%;" border="0" cellpadding="0" cellspacing="0">
<tbody>

<tr>
<td style="width: 20%;">Original Authors:</td>
<td>Rich Geldreich and Tenacious Software LLC</td>
</tr>

<tr>
<td>Website:</td>
<td>https://github.com/richgel999/miniz</td>
</tr>

<tr>
<td>Licensed Under:</td>
<td><a href="licenses/miniz.txt">MIT License</a></td>
</tr>

</tbody>
</table>

## Optional Dependencies
These dependencies are only needed if you use the plugins they relate to, or you enable them in the source build.

### SDL2
<table style="text-align: left; width: 100%" border="0" cellpadding="0" cellspacing="0">
<tbody>
<tr>
<td style="width: 20%;">
Original Authors:</td>
<td>
Many</td>
</tr>
<tr>
<td>
Website:</td>
<td>
https://www.libsdl.org/</td>
</tr>
<tr>
<td>
Licensed Under:</td>
<td>
<a href="licenses/zlib.txt">Zlib License</a></td>
</tr>
<tr>
<td>
Needed By:</td>
<td>
Bites Component</td>
</tr>
</tbody>
</table>

### NVidia Cg

<table style="text-align: left; width: 100%;" border="0" cellpadding="0" cellspacing="0">
<tbody>

<tr>
<td style="width: 20%;">Original Authors:</td>
<td>NVidia</td>
</tr>

<tr>
<td>Website:</td>
<td>http://developer.nvidia.com</td>
</tr>

<tr>
<td>Licensed Under:</td>
<td>Custom free license (binary only)</td>
</tr>

<tr>
<td>Needed By:</td>
<td>Plugin_CgProgramManager</td>
</tr>

</tbody>
</table>

### STB Image

<table style="text-align: left; width: 100%;" border="0" cellpadding="0" cellspacing="0">
<tbody>

<tr>
    <td style="width: 20%;">Original Authors:</td>
    <td>Sean Barrett<br />
    </td>
</tr>

<tr>
    <td>Website:</td>
    <td>https://github.com/nothings/stb<br />
    </td>
</tr>

<tr>
    <td>Licensed Under:</td>
    <td>public domain</td>
</tr>

<tr>
<td>Needed By:</td>
<td>Codec_STBI</td>
</tr>

</tbody>
</table>

### OpenEXR

<table style="text-align: left; width: 100%;" border="0" cellpadding="0" cellspacing="0">
<tbody>

<tr>
<td style="width: 20%;">Original Authors:</td>
<td>Industrial Light and Magic</td>
</tr>

<tr>
<td>Website:</td>
<td>http://www.openexr.com</td>
</tr>

<tr>
<td>Licensed Under:</td>
<td><a href="http://www.xfree86.org/3.3.6/COPYRIGHT2.html#5">Modified BSD License</a></td>
</tr>

<tr>
<td>Needed By:</td>
<td>Codec_EXR</td>
</tr>

</tbody>
</table>

### pugixml

<table>
<tbody>
<tr>
<td style="width: 20%;">
Original Authors:</td>
<td>
Arseny Kapoulkine</td>
</tr>
<tr>
<td>
Website:</td>
<td>
 https://pugixml.org/</td>
</tr>
<tr>
<td>
Licensed Under:</td>
<td>
<a href="licenses/mit.txt">MIT License</a></td>
</tr>

<tr>
<td>Needed By:</td>
<td>OgreXMLConverter, Plugin_DotScene</td>
</tr>

</tbody>
</table>

## Source code used in-place in OGRE

<ul>
<li>
    <p style="margin-bottom: 0cm;">Many of the maths/spatial routines
        were adapted from work by Geometric Tools, LLC, Copyright (c) 1998-2010 and licensed under the Boost software license.</p>

</li>

</ul>

## Art credits for demos

<ul>
    <li>
        <p style="margin-bottom: 0cm;">Matt Anderson at
            <a href="http://www.The3dStudio.com/">www.The3dStudio.com</a> who
            kindly gave permission for the use of some textures. These textures are used with permission of
            <a href="http://www.the3dstudio.com/">www.The3dStudio.com</a> and may
            not be re-distributed, sold, or given away except in the form of
            rendered images, animations, or real time 3D applications when credit
            is given to <a href="http://www.the3dstudio.com/">www.The3dStudio.com</a>.
            The known remaining The3dStudio files are
            <code>materials/textures/BumpyMetal.jpg</code>,
            <code>materials/textures/RustedMetal.jpg</code>,
            <code>materials/textures/Water01.jpg</code> and
            <code>materials/textures/Water02.jpg</code>.</p>
    </li>
    <li>
        <p style="margin-bottom: 0cm;">Jonathan Clark at
            <a href="http://www.jonathanclark.com/">http://www.jonathanclark.com</a>
            for some Golgotha textures that were released to the public domain,
            including <code>materials/textures/egyptrockyfull.jpg</code>.</p>
    </li>
    <li>
        <p style="margin-bottom: 0cm;">The 'Raptor Assault Gunboat' mesh
            &amp; texture are &copy; 2002 by Adrian 'cearny' Cearnau.</p>
    </li>
    <li>
        <p style="margin-bottom: 0cm;">The robot and ninja mesh, textures
            (<code>r2skin.jpg</code>, <code>nskingr.jpg</code>) and animation are
            by <a href="http://www.psionic3d.co.uk/">Psionic</a>, kindly made
            available from the <a href="http://www.insanesoftware.de/">CharacterFX</a>
            site.</p>
    </li>
    <li>
        <p style="margin-bottom: 0cm;">The 'Razor 2' mesh is by <a href="https://github.com/dennizzzz">Dennis
            Verbeek</a> and can be used freely.</p>
    </li>
    <li>
        <p style="margin-bottom: 0cm;">Skyboxes in <code>cubemapsJS.zip</code> are
            &copy; <a href="http://www.schlorb.com/">Johannes Schloerb</a>, used
            with permission.</p>
    </li>
    <li>
        <p><code>gras_02.png</code> is courtesy of Mathias 'freezer' Walch.</p>
    </li>
    <li>
        <p><code>grassWalpha.tga</code> is by Ben Cloward
            (<a href="https://www.bencloward.com/textures_extra.shtml">Ben Cloward's Texture Archive</a>).</p>
    </li>
    <li>
        <p>The 'Cuckoo' TrueType font is provided by http://www.downloadheaven.co.uk.</p>
    </li>
    <li>
        <p><code>ctrl_freak.ttf</code> in <code>Media/packs/SdkTrays.zip</code> is
            &copy; 2001 Graham Meade, Apostrophic Lab (all rights reserved).</p>
    </li>
    <li>
        <p><code>forkawesome-webfont.ttf</code> in <code>Media/packs/SdkTrays.zip</code>
            is Fork Awesome, licensed under the SIL Open Font License 1.1; it is
            based on Font Awesome 4.7.0 by Dave Gandy.
            <a href="https://forkawesome.github.io/Fork-Awesome/license/">https://forkawesome.github.io/Fork-Awesome/license/</a></p>
    </li>
    <li>Softimage|XSI sample media files (facial.mesh, jaiqua.mesh and associated files) are provided courtesy of Avid Technology, Inc.<br />
        &copy; 2004 Avid Technology, Inc. All rights
        reserved. Avid is either a registered trademark or trademark of Avid
        Technology, Inc. in the United States and/or other countries.
    </li>
    <li>
        <p>The Sibenik Cathedral model and associated textures by Marko Dabrovic,
            &copy; 2002 Marko Dabrovic, licensed under a Creative Commons
            Attribution-NonCommercial (CC BY-NC) license:
            <a href="mailto:marko@3lhd.com">marko@3lhd.com</a>.</p>
    </li>
    <li>
        <p>Battle Damaged Sci-fi Helmet - PBR: original model by theblueturtle_,
            published under a Creative Commons Attribution-NonCommercial 4.0
            license; glTF rebuild and conversion by ctxwing, published under a
            Creative Commons Attribution 4.0 license
            (<a href="https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/DamagedHelmet">Khronos glTF Sample Assets</a>).</p>
    </li>
    <li>
        <p>Smoke15Frames.png by Beast, published under CC0:
            <a href="https://opengameart.org/content/smoke-aura">https://opengameart.org/content/smoke-aura</a></p>
    </li>
    <li>
        <p>Earth-Color10x6.astc and Texture.pkm by ARM Limited, published under MIT:
            <a href="https://github.com/ARM-software/opengl-es-sdk-for-android">https://github.com/ARM-software/opengl-es-sdk-for-android</a></p>
    </li>
    <li>
        <p>The studio_garden cubemap (<code>packs/cubemap.zip</code>) and diffuse
            faces (<code>PBR/studio_garden_diffuse_*.png</code>) are adapted from
            Sergej Majboroda, published under CC0:
            <a href="https://polyhaven.com/a/studio_garden">https://polyhaven.com/a/studio_garden</a></p>
    </li>
    <li>
        <p>lego.mesh adapted with Mini-Splatting2 (Guangchi Fang and Bing Wang) on
            the NeRF synthetic lego scene (Ben Mildenhall, et al.), originally by
            Heinzelnisse, published under CC BY-NC 4.0:
            <a href="https://www.blendswap.com/blend/11490">https://www.blendswap.com/blend/11490</a></p>
    </li>
    <li>
        <p>Sinbad character model, textures and animation by Zi Ye, published
            under CC BY-SA 3.0; see <code>packs/Sinbad.zip</code>
            <code>README.txt</code>.</p>
    </li>
</ul>
