// Made by Tools/Blender/export_cpp.py. Do not edit by hand.
// FlatBay: 8 triangles, 16 vertices

namespace AutoData_FlatBay
{
static const int32 Positions[] = {
	-2600,1300,14,2600,1300,14,2600,1200,14,-2600,1200,14,-2600,1250,14,-2500,1250,14,-2500,-1250,14,-2600,-1250,14,
	-2600,-1200,14,2600,-1200,14,2600,-1300,14,-2600,-1300,14,2500,1250,14,2600,1250,14,2600,-1250,14,2500,-1250,14,
};
static const int8 Normals[] = {
	0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,
	0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,0,0,127,
};
static const int32 Indices[] = {
	0,1,2,0,2,3,4,5,6,4,6,7,8,9,10,8,10,11,12,13,14,12,14,15,
};
static const FAutoModelSection Sections[] = {
	{ 0x3f72b8, 0, 16, 0, 24 },
};
static const FAutoModel Model = { Positions, Normals, nullptr, Indices, Sections, 1, 0.1f, -1, nullptr, nullptr };
}
