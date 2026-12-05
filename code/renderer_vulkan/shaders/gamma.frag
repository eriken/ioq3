#version 450

/*
/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2017-2025 Artem Kharytoniuk
Copyright (C) 2019-2024 Sui Jingfeng and the vkQuake3 contributors

This file is part of the Vulkan renderer of ioquake3, ported from vkQuake3
(https://github.com/suijingfeng/vkQuake3), whose Vulkan code is a C
conversion of the Vulkan backend of Quake-III-Arena-Kenny-Edition
(https://github.com/kennyalive/Quake-III-Arena-Kenny-Edition).

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

// Copies the rendered scene to the swapchain image, applying r_gamma and
// then the overbright scale, like the hardware gamma ramp used to.

layout(set = 0, binding = 0) uniform sampler2D scene;

layout(push_constant) uniform PushConstants {
    float overbright;   // 1 << r_overBrightBits
    float invGamma;     // 1 / r_gamma
} pc;

layout(location = 0) out vec4 out_color;

void main() {
    vec3 color = texelFetch(scene, ivec2(gl_FragCoord.xy), 0).rgb;
    color = pow(color, vec3(pc.invGamma)) * pc.overbright;
    out_color = vec4(clamp(color, 0.0, 1.0), 1.0);
}
