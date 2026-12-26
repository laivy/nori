#pragma once

static const uint primitive_texture = 0;
static const uint primitive_rectangle = 1;
static const uint primitive_ellipse = 2;
static const uint primitive_polygon = 3;
static const uint primitive_polyline = 4;

struct pixel_input
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation float2 lower : TEXCOORD1;
    nointerpolation float2 upper : TEXCOORD2;
    nointerpolation float2 half_size : TEXCOORD3;
    nointerpolation uint type : TEXCOORD4;
    nointerpolation float radius : TEXCOORD5;
    nointerpolation float outline_width : TEXCOORD6;
    nointerpolation uint2 edges : TEXCOORD7;
    nointerpolation uint cap : TEXCOORD8;
    nointerpolation uint join : TEXCOORD9;
    nointerpolation float4 color : COLOR0;
};
