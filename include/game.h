#pragma once
#include "mateo_math.h"
#include "renderer.h"

void add_tree();
void add_bush();
void add_stone_wall();

void print_statics();

v2 WorldToScreen(v3 world_pos, mat4 view_proj);

InstanceData MakeModelInstance(v3 pos, float scale, float angle, uint32_t id, uint32_t skinned, uint32_t bone_offset, v4 color);
InstanceDataWire MakeCylinderInstance(float x, float y, float z, float r, float h, v4 color);
InstanceDataWire MakeSphereInstance(float x, float y, float z, float r, float h, v4 color);

void WriteLargeBarEnemy(v3 pos, float height, float hp);
void WriteLargeBar(v3 pos, float height, float hp);
void WriteSmallBar(v3 pos, float height);
void WriteAbilityUI(v2 pos, v2 uv);

void UpdateEntityAnimation(Entity* entity, ModelMeshes* mesh, double delta);
void CheckAnimationEvents(Entity* entity, double delta, uint32_t player_id);
void SetEntityAnimation(Entity* entity, uint32_t new_anim_id, bool loop);
void SampleBakedAnimation(ModelMeshes* mesh, int anim_id, double time, bool is_looping, std::vector<mat4>& dest_bones);
void CalculateBones(Entity* player, ModelMeshes* mesh, std::vector<mat4>* out_bones, std::vector<mat4>* prev_bones, std::vector<mat4>* curr_bones);
void UploadBonesGPU(Entity* player, std::vector<mat4>& bones_data, uint64_t bone_offset);
void EvaluateAnimations(double delta);

void UploadGPU();
void UpdateCamPosition(double delta);
void UpdateLocal();
void UpdateLocalCDs();
void UpdateEnemy();
void CheckMouseHover();
void Render();

void UpdateGame(double delta);