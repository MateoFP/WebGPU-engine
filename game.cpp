#include "include/game.h"
#include "include/renderer.h"

void add_tree()
{
    ModelMeshes& model = vk.model_meshes[2];
    if (model.active_instances == model.max_instances) return;
    vk.model_meshes[2].active_instances++;

    for (uint32_t i = 0; i < model.submesh_count; ++i)
    {
        vk.indirect_cmds[model.submesh_index + i].instance_count = model.active_instances;
    }

    size_t indirect_upload_size = 100 * sizeof(DrawIndexedIndirectCommand);
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, indirect_upload_size);

    uint32_t index = model.base_instance + model.active_instances - 1;
    vk.instance_data[index].matrix = TSR({ gc.player_local[web.host_id].dest.x, gc.player_local[web.host_id].dest.y, -1.0f }, 3.25f, 0.0f);
    vk.instance_data[index].id = 6;
    vk.instance_data[index].skinned = 0;
    vk.instance_data[index].color = { 0.5f, 0.5f, 0.5f, 1.0f };

    uint64_t gpu_byte_offset = index * sizeof(InstanceData);
    size_t instance_upload_size = sizeof(InstanceData) * 1;
    const void* cpu_data_pointer = &vk.instance_data[index];
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, gpu_byte_offset, cpu_data_pointer, instance_upload_size);
}
void add_bush()
{
    ModelMeshes& model = vk.model_meshes[3];
    if (model.active_instances == model.max_instances) return;
    vk.model_meshes[3].active_instances++;

    for (uint32_t i = 0; i < model.submesh_count; ++i)
    {
        vk.indirect_cmds[model.submesh_index + i].instance_count = model.active_instances;
    }

    size_t indirect_upload_size = 100 * sizeof(DrawIndexedIndirectCommand);
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, indirect_upload_size);

    uint32_t index = model.base_instance + model.active_instances - 1;
    vk.instance_data[index].matrix = TSR({ gc.player_local[web.host_id].dest.x, gc.player_local[web.host_id].dest.y, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[index].id = 7;
    vk.instance_data[index].skinned = 0;
    vk.instance_data[index].color = { 0.5f, 0.5f, 0.5f, 1.0f };

    uint64_t gpu_byte_offset = index * sizeof(InstanceData);
    size_t instance_upload_size = sizeof(InstanceData) * 1;
    const void* cpu_data_pointer = &vk.instance_data[index];
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, gpu_byte_offset, cpu_data_pointer, instance_upload_size);
}
void add_stone_wall()
{
    ModelMeshes& model = vk.model_meshes[4];
    if (model.active_instances == model.max_instances) return;
    vk.model_meshes[4].active_instances++;

    for (uint32_t i = 0; i < model.submesh_count; ++i)
    {
        vk.indirect_cmds[model.submesh_index + i].instance_count = model.active_instances;
    }

    size_t indirect_upload_size = 100 * sizeof(DrawIndexedIndirectCommand);
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, indirect_upload_size);

    uint32_t index = model.base_instance + model.active_instances - 1;
    vk.instance_data[index].matrix = TSR({ gc.player_local[web.host_id].dest.x, gc.player_local[web.host_id].dest.y, 0.0f }, 1.0f, 0.0f);
    vk.instance_data[index].id = 8;
    vk.instance_data[index].skinned = 0;
    vk.instance_data[index].color = { 0.5f, 0.5f, 0.5f, 1.0f };

    uint64_t gpu_byte_offset = index * sizeof(InstanceData);
    size_t instance_upload_size = sizeof(InstanceData) * 1;
    const void* cpu_data_pointer = &vk.instance_data[index];
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, gpu_byte_offset, cpu_data_pointer, instance_upload_size);
}
void remove_tree()
{
    ModelMeshes& model = vk.model_meshes[2];
    if (model.active_instances <= 1) return;
    vk.model_meshes[2].active_instances--;

    for (uint32_t i = 0; i < model.submesh_count; ++i)
    {
        vk.indirect_cmds[model.submesh_index + i].instance_count = model.active_instances;
    }

    size_t indirect_upload_size = 100 * sizeof(DrawIndexedIndirectCommand);
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, indirect_upload_size);
}
void print_statics()
{
    ModelMeshes& model_bush = vk.model_meshes[3];

    printf("//--- BUSH: \n");
    for (int i = 0; i < model_bush.active_instances; i++)
    {
        int index = i + model_bush.base_instance;
        float x = vk.instance_data[index].matrix.column[3].x;
        float y = vk.instance_data[index].matrix.column[3].y;
        printf("vk.instance_data[%d].matrix = TSR({ %.2f, %.2f, 0.0f }, 0.5f, 0.0f);\n", index, x, y);
        /*
        printf("vk.instance_data[%d].id = 6;\n", i);
        printf("vk.instance_data[%d].skinned = 0;\n", i);
        printf("vk.instance_data[%d].color = { 0.5f, 0.5f, 0.5f, 1.0f };\n", i);
        */
    }
    printf("//---\n");
}

v2 WorldToScreen(v3 world_pos, mat4 view_proj)
{
    float clip_x = world_pos.x * view_proj.column[0].x + world_pos.y * view_proj.column[1].x + world_pos.z * view_proj.column[2].x + view_proj.column[3].x;
    float clip_y = world_pos.x * view_proj.column[0].y + world_pos.y * view_proj.column[1].y + world_pos.z * view_proj.column[2].y + view_proj.column[3].y;
    float clip_w = world_pos.x * view_proj.column[0].w + world_pos.y * view_proj.column[1].w + world_pos.z * view_proj.column[2].w + view_proj.column[3].w;

    float ndc_x = clip_x / clip_w;
    float ndc_y = clip_y / clip_w;

    v2 position_2d;
    position_2d.x = (ndc_x + 1.0f) * 0.5f * (float)win.x;
    position_2d.y = (1.0f - ndc_y) * 0.5f * (float)win.y;

    return position_2d;
}

InstanceData MakeModelInstance(v3 pos, float scale, float angle, uint32_t id, uint32_t skinned, uint32_t bone_offset, v4 color)
{
    InstanceData inst = {};
    inst.matrix = TSR({ pos }, scale, angle);
    inst.id = id;
    inst.skinned = skinned;
    inst.bone_offset = bone_offset;
    inst.color = color;

    return inst;
}
InstanceDataWire MakeCylinderInstance(float x, float y, float z, float r, float h, v4 color)
{
    InstanceDataWire inst = {};
    inst.id = 2;
    inst.color = color;

    inst.min = { x - r,  y - r,  z, 0.0f };
    inst.max = { x + r,  y + r,  z + h, 0.0f };

    return inst;
}
InstanceDataWire MakeSphereInstance(float x, float y, float z, float r, float h, v4 color)
{
    InstanceDataWire inst = {};
    inst.id = 3;
    inst.color = color;

    inst.min = { x - r,  y - r,  z, 0.0f };
    inst.max = { x + r,  y + r,  z + h, 0.0f };

    return inst;
}

void WriteLargeBarEnemy(v3 pos, float height, float hp)
{
    uint32_t offset = vk.active_ui;

    v2 bar = WorldToScreen({ pos.x, pos.y, pos.z + height }, gc.gubo.projView);
    bar.x -= 50.0f;
    bar.y -= 45.0f;

    vk.instance_data_ui[offset].uv = { 0.0f, 0.0f };
    vk.instance_data_ui[offset].size = { 100.0f, 18.0f };
    vk.instance_data_ui[offset].pos = { bar };

    vk.instance_data_ui[offset + 1].uv = { 300.0f, 0.0f };
    vk.instance_data_ui[offset + 1].size = { hp, 18.0f };
    vk.instance_data_ui[offset + 1].pos = { bar };

    vk.instance_data_ui[offset + 2].uv = { 200.0f, 0.0f };
    vk.instance_data_ui[offset + 2].size = { 100.0f, 18.0f };
    vk.instance_data_ui[offset + 2].pos = { bar };

    vk.active_ui = vk.active_ui + 3;
}
void WriteLargeBar(v3 pos, float height, float hp)
{
    uint32_t offset = vk.active_ui;

    v2 bar = WorldToScreen({ pos.x, pos.y, pos.z + height }, gc.gubo.projView);
    bar.x -= 50.0f;
    bar.y -= 45.0f;

    vk.instance_data_ui[offset].uv = { 0.0f, 0.0f };
    vk.instance_data_ui[offset].size = { 100.0f, 18.0f };
    vk.instance_data_ui[offset].pos = { bar };

    vk.instance_data_ui[offset + 1].uv = { 100.0f, 0.0f };
    vk.instance_data_ui[offset + 1].size = { hp, 18.0f };
    vk.instance_data_ui[offset + 1].pos = { bar };

    vk.instance_data_ui[offset + 2].uv = { 200.0f, 0.0f };
    vk.instance_data_ui[offset + 2].size = { 100.0f, 18.0f };
    vk.instance_data_ui[offset + 2].pos = { bar };

    vk.active_ui = vk.active_ui + 3;
}
void WriteSmallBar(v3 pos, float height)
{
    uint32_t offset = vk.active_ui;

    v2 bar = WorldToScreen({ pos.x, pos.y, pos.z + height }, gc.gubo.projView);
    bar.x -= 25.0f;
    bar.y -= 45.0f;

    vk.instance_data_ui[offset].uv = { 0.0f, 19.0f };
    vk.instance_data_ui[offset].size = { 50.0f, 7.0f };
    vk.instance_data_ui[offset].pos = { bar };

    vk.instance_data_ui[offset + 1].uv = { 100.0f, 19.0f };
    vk.instance_data_ui[offset + 1].size = { 50.0f, 7.0f };
    vk.instance_data_ui[offset + 1].pos = { bar };

    vk.active_ui = vk.active_ui + 2;
}
void WriteAbilityUI(v2 pos, v2 uv)
{
    uint32_t offset = vk.active_ui;

    vk.instance_data_ui[offset].uv = { uv };
    vk.instance_data_ui[offset].size = { 52.0f, 52.0f };
    vk.instance_data_ui[offset].pos = { pos };

    vk.active_ui = vk.active_ui + 1;
}

void UpdateEntityAnimation(Entity* entity, float delta)
{
    ModelMeshes* mesh = &vk.model_meshes[1];
    if (!mesh) return;

    BakedAnimation& baked = mesh->baked_animations[entity->current_anim_id];
    if (baked.frames.empty()) return;

    double duration = (double)baked.frames.size() / 60.0;
    entity->anim_time += (double)delta * entity->anim_speed;

    if (entity->is_looping && duration > 0.0)
    {
        while (entity->anim_time >= duration)
        {
            entity->anim_time -= duration;
        }
    }
    else if (entity->anim_time > duration)
    {
        entity->anim_time = duration;
    }

    if (entity->blend_weight < 1.0f)
    {
        entity->blend_weight += delta / entity->blend_duration;
        if (entity->blend_weight > 1.0f)
        {
            entity->blend_weight = 1.0f;
        }

        if (entity->prev_anim_id < ArrayCount(mesh->animation))
        {
            BakedAnimation& prev_baked = mesh->baked_animations[entity->prev_anim_id];
            if (!prev_baked.frames.empty())
            {
                double prev_duration = (double)prev_baked.frames.size() / 60.0;

                entity->prev_anim_time += (double)delta * entity->anim_speed;

                if (entity->is_looping && prev_duration > 0.0)
                {
                    while (entity->prev_anim_time >= prev_duration)
                    {
                        entity->prev_anim_time -= prev_duration;
                    }
                }
                else if (entity->prev_anim_time > prev_duration)
                {
                    entity->prev_anim_time = prev_duration;
                }
            }
        }
    }
}
void CheckAnimationEvents(Entity* entity, double delta, uint32_t player_id)
{
    if (entity->anim_time < entity->prev_anim_time)
    {
        entity->triggered_this_loop = false;
    }
    if ((!entity->triggered_this_loop) && (entity->anim_time >= 0.25f) && (entity->current_anim_id == 3))
    {
        #ifdef __EMSCRIPTEN__
        JS_PlaySound("click", 1.0f);
        #endif
        entity->triggered_this_loop = true;
    }
    if (entity->current_anim_id != 5)
    {
        entity->e_casting = false;
        entity->q_casting = false;
    }
    if ((!entity->triggered_this_loop) && (entity->anim_time >= 0.1f) && (entity->current_anim_id == 5) && (entity->e_casting))
    {
        entity->e_casting = false;
        entity->triggered_this_loop = true;
        entity->e_spell.cd = 6.0f;
        entity->e_spell.counter = 0.0f;
    }
    if ((!entity->triggered_this_loop) && (entity->anim_time >= 0.5f) && (entity->current_anim_id == 5) && (entity->q_casting))
    {
        entity->q_casting = false;
        entity->triggered_this_loop = true;
        entity->q_spell.cd = 15.0f;
        entity->q_spell.counter = 0.0f;
    }

    entity->prev_anim_time = entity->anim_time;
}
void SetEntityAnimation(Entity* entity, uint32_t new_anim_id, bool loop)
{
    if (entity->current_anim_id != new_anim_id)
    {
        entity->prev_anim_id = entity->current_anim_id;
        entity->prev_anim_time = entity->anim_time;
        entity->triggered_this_loop = false;

        entity->current_anim_id = new_anim_id;
        entity->anim_time = 0.0;
        entity->is_looping = loop;

        entity->blend_weight = 0.0f;
    }
}
void SampleBakedAnimation(ModelMeshes* mesh, int anim_id, double time, bool is_looping, std::vector<mat4>& dest_bones)
{
    dest_bones.clear();
    if (!mesh) return;
    if (anim_id < 0 || anim_id >= ArrayCount(mesh->animation)) return;
    const BakedAnimation& baked = mesh->baked_animations[anim_id];
    if (baked.frames.empty()) return;

    double sample_rate = 60.0;
    double exact_frame = time * sample_rate;
    int total_frames = (int)baked.frames.size();

    if (is_looping && total_frames > 0)
    {
        exact_frame = fmod(exact_frame, (double)total_frames);
        if (exact_frame < 0.0) exact_frame += (double)total_frames;
    }

    int frame_a = (int)floor(exact_frame);
    int frame_b = frame_a + 1;
    float t = (float)(exact_frame - frame_a);

    if (is_looping)
    {
        frame_a = frame_a % total_frames;
        frame_b = frame_b % total_frames;
    }
    else
    {
        if (frame_a >= total_frames)
        {
            frame_a = total_frames - 1;
            frame_b = frame_a;
            t = 0.0f;
        }
        if (frame_b >= total_frames)
        {
            frame_b = total_frames - 1;
        }
    }

    const auto& mat_a = baked.frames[frame_a].bone_matrices;
    const auto& mat_b = baked.frames[frame_b].bone_matrices;

    dest_bones.resize(mat_a.size());
    for (size_t b = 0; b < mat_a.size(); ++b)
    {
        mat4 m = {};
        for (int c = 0; c < 4; ++c)
        {
            m.column[c].x = mat_a[b].column[c].x * (1.0f - t) + mat_b[b].column[c].x * t;
            m.column[c].y = mat_a[b].column[c].y * (1.0f - t) + mat_b[b].column[c].y * t;
            m.column[c].z = mat_a[b].column[c].z * (1.0f - t) + mat_b[b].column[c].z * t;
            m.column[c].w = mat_a[b].column[c].w * (1.0f - t) + mat_b[b].column[c].w * t;
        }
        dest_bones[b] = m;
    }
}
void CalculateBones(Entity* player)
{
    ModelMeshes* mesh = &vk.model_meshes[1];
    if (!mesh->mesh || mesh->mesh->skin_deformers.count == 0) return;
    ufbx_skin_deformer* skin = mesh->mesh->skin_deformers.data[0];

    player->bones_data.clear();

    if (player->blend_weight >= 1.0f || player->prev_anim_id == player->current_anim_id)
    {
        SampleBakedAnimation(mesh, player->current_anim_id, player->anim_time, player->is_looping, player->bones_data);
    }
    else
    {
        SampleBakedAnimation(mesh, player->prev_anim_id, player->prev_anim_time, player->is_looping, player->prev_bones);
        SampleBakedAnimation(mesh, player->current_anim_id, player->anim_time, player->is_looping, player->curr_bones);

        float w = player->blend_weight;
        float inv_w = 1.0f - w;

        player->bones_data.resize(skin->clusters.count);
        for (size_t b = 0; b < skin->clusters.count; ++b)
        {
            mat4 m = {};
            for (int c = 0; c < 4; ++c)
            {
                m.column[c].x = player->prev_bones[b].column[c].x * inv_w + player->curr_bones[b].column[c].x * w;
                m.column[c].y = player->prev_bones[b].column[c].y * inv_w + player->curr_bones[b].column[c].y * w;
                m.column[c].z = player->prev_bones[b].column[c].z * inv_w + player->curr_bones[b].column[c].z * w;
                m.column[c].w = player->prev_bones[b].column[c].w * inv_w + player->curr_bones[b].column[c].w * w;
            }
            player->bones_data[b] = m;
        }
    }
}
void UploadBonesGPU(Entity* player)
{
    if (player->bones_data.empty()) return;

    uint64_t gpu_byte_offset = (uint64_t)player->instance_data.bone_offset * sizeof(mat4);
    uint32_t upload_size = sizeof(mat4) * player->bones_data.size();

    wgpuQueueWriteBuffer(vk.queue, vk.bones_buffer.buffer, gpu_byte_offset, player->bones_data.data(), upload_size);
}
void EvaluateAnimations(double delta)
{
    uint32_t local_anim = 1;
    gc.player_local[web.host_id].anim_speed = 1.0f;

    if (gc.player_local[web.host_id].rolling)
    {
        local_anim = 2;
        gc.player_local[web.host_id].anim_speed = 3.0f;
    }
    else if (gc.player_local[web.host_id].a_clicking)
    {
        local_anim = 3;
    }
    else if (gc.player_local[web.host_id].e_casting || gc.player_local[web.host_id].q_casting)
    {
        local_anim = 5;
    }
    else if ((gc.player_local[web.host_id].moving) && (gc.player_server[web.host_id].status_flags & IS_D_CLICKING))
    {
        local_anim = 6;
        gc.player_local[web.host_id].anim_speed = 1.5f;
    }
    else if (gc.player_local[web.host_id].moving)
    {
        local_anim = 4;
    }
    SetEntityAnimation(&gc.player_local[web.host_id], local_anim, true);

    uint32_t enemy_anim = 1;
    gc.player_local[web.guest_id].anim_speed = 1.0f;

    if (gc.player_server[web.guest_id].status_flags & IS_ROLLING)
    {
        enemy_anim = 2;
        gc.player_local[web.guest_id].anim_speed = 2.8f;
    }
    else if (gc.player_server[web.guest_id].status_flags & IS_A_CLICKING)
    {
        enemy_anim = 3;
    }
    else if (gc.player_server[web.guest_id].status_flags & IS_E_CLICKING || gc.player_server[web.guest_id].status_flags & IS_Q_CLICKING)
    {
        enemy_anim = 5;
    }
    else if ((gc.player_server[web.guest_id].status_flags & IS_MOVING) && (gc.player_server[web.guest_id].status_flags & IS_D_CLICKING))
    {
        enemy_anim = 6;
        gc.player_local[web.guest_id].anim_speed = 1.5f;
    }
    else if (gc.player_server[web.guest_id].status_flags & IS_MOVING)
    {
        enemy_anim = 4;
    }
    SetEntityAnimation(&gc.player_local[web.guest_id], enemy_anim, true);

    UpdateEntityAnimation(&gc.player_local[web.host_id], delta);
    UpdateEntityAnimation(&gc.player_local[web.guest_id], delta);

    CheckAnimationEvents(&gc.player_local[web.host_id], delta, web.host_id);
    CheckAnimationEvents(&gc.player_local[web.guest_id], delta, web.guest_id);
}

void UploadGPU()
{
    gc.cam.view = mat4_look_at(gc.cam.pos, gc.cam.look_at, { 0.0f, 0.0f, 1.0f });
    gc.gubo.projView = mat4_multiply(gc.cam.proj, gc.cam.view);
    wgpuQueueWriteBuffer(vk.queue, vk.gubo_buffer.buffer, 0, &gc.gubo, sizeof(gc.gubo));

    if (web.host_id == 0)
    {
        vk.instance_data[vk.model_meshes[1].base_instance] = MakeModelInstance({ gc.player_local[web.host_id].pos.x, gc.player_local[web.host_id].pos.y, 0.2f },
            2.20f, gc.player_local[web.host_id].angle, 3, 1, 0, { 0.0f, 0.0f, 0.0f , 1.0f });

        vk.instance_data[vk.model_meshes[1].base_instance + 1] = MakeModelInstance({ gc.player_local[web.guest_id].pos.x, gc.player_local[web.guest_id].pos.y, 0.2f },
            2.20f, gc.player_local[web.guest_id].angle, 4, 1, 66, { 0.0f, 0.0f, 0.0f , 1.0f });
    }
    else
    {
        vk.instance_data[vk.model_meshes[1].base_instance] = MakeModelInstance({ gc.player_local[web.host_id].pos.x, gc.player_local[web.host_id].pos.y, 0.2f },
            2.20f, gc.player_local[web.host_id].angle, 4, 1, 0, { 0.0f, 0.0f, 0.0f , 1.0f });

        vk.instance_data[vk.model_meshes[1].base_instance + 1] = MakeModelInstance({ gc.player_local[web.guest_id].pos.x, gc.player_local[web.guest_id].pos.y, 0.2f },
            2.20f, gc.player_local[web.guest_id].angle, 3, 1, 66, { 0.0f, 0.0f, 0.0f , 1.0f });
    }

    size_t start_index = vk.model_meshes[1].base_instance;
    uint64_t gpu_byte_offset = start_index * sizeof(InstanceData);
    size_t instance_upload_size = sizeof(InstanceData) * 2;
    const void* cpu_data_pointer = &vk.instance_data[start_index];
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, gpu_byte_offset, cpu_data_pointer, instance_upload_size);

#ifdef __EMSCRIPTEN__
    gc.player_local[web.host_id].hp = gc.player_server[web.host_id].hp;
    if (gc.player_server[web.host_id].hp == 0.0f)
    {
        gc.player_local[web.host_id].hp = 100.0f;
    }

    gc.player_local[web.guest_id].hp = gc.player_server[web.guest_id].hp;
    if (gc.player_server[web.guest_id].hp == 0.0f)
    {
        gc.player_local[web.guest_id].hp = 100.0f;
    }
#endif
    vk.active_ui = 0;
    //WriteSmallBar(minion.position, 1.0f);
    WriteLargeBarEnemy(gc.player_local[web.guest_id].pos, 3.7f, gc.player_local[web.guest_id].hp);
    WriteLargeBar(gc.player_local[web.host_id].pos, 3.7f, gc.player_local[web.host_id].hp);

    float ability_ui_x = (win.x / 2.0f) - 159.0f;
    float ability_ui_y = win.y - (win.y / 8.5f);

    v2 e_ui_pos         = { ability_ui_x + 106.0f, ability_ui_y };
    v2 inst_heal_ui_pos = { ability_ui_x + 159.0f,  ability_ui_y };
    v2 heal_ui_pos      = { ability_ui_x + 212.0f, ability_ui_y };
    v2 roll_ui_pos      = { ability_ui_x + 265.0f, ability_ui_y };

    if (gc.player_local[web.host_id].q_spell.cd == 0.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 0.0f, 460.0f });
    else if (gc.player_local[web.host_id].q_spell.cd < 3.0f && gc.player_local[web.host_id].q_spell.cd > 2.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 106.0f, 354.0f });
    else if (gc.player_local[web.host_id].q_spell.cd < 2.0f && gc.player_local[web.host_id].q_spell.cd > 1.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 53.0f, 354.0f });
    else if (gc.player_local[web.host_id].q_spell.cd < 1.0f && gc.player_local[web.host_id].q_spell.cd > 0.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 0.0f, 354.0f });

    if (gc.player_local[web.host_id].e_spell.cd == 0.0f) WriteAbilityUI({ e_ui_pos }, { 106.0f, 460.0f });
    else if (gc.player_local[web.host_id].e_spell.cd < 3.0f && gc.player_local[web.host_id].e_spell.cd > 2.0f) WriteAbilityUI({ e_ui_pos }, { 106.0f, 354.0f });
    else if (gc.player_local[web.host_id].e_spell.cd < 2.0f && gc.player_local[web.host_id].e_spell.cd > 1.0f) WriteAbilityUI({ e_ui_pos }, { 53.0f, 354.0f });
    else if (gc.player_local[web.host_id].e_spell.cd < 1.0f && gc.player_local[web.host_id].e_spell.cd > 0.0f) WriteAbilityUI({ e_ui_pos }, { 0.0f, 354.0f });

    if (gc.player_local[web.host_id].inst_heal_cd == 0.0f) WriteAbilityUI({ inst_heal_ui_pos }, { 159.0f, 460.0f });
    else if (gc.player_local[web.host_id].inst_heal_cd < 3.0f && gc.player_local[web.host_id].inst_heal_cd > 2.0f) WriteAbilityUI({ inst_heal_ui_pos }, { 106.0f, 354.0f });
    else if (gc.player_local[web.host_id].inst_heal_cd < 2.0f && gc.player_local[web.host_id].inst_heal_cd > 1.0f) WriteAbilityUI({ inst_heal_ui_pos }, { 53.0f, 354.0f });
    else if (gc.player_local[web.host_id].inst_heal_cd < 1.0f && gc.player_local[web.host_id].inst_heal_cd > 0.0f) WriteAbilityUI({ inst_heal_ui_pos }, { 0.0f, 354.0f });

    if (gc.player_local[web.host_id].heal_cd == 0.0f) WriteAbilityUI({ heal_ui_pos }, { 212.0f, 460.0f });
    else if (gc.player_local[web.host_id].heal_cd < 3.0f && gc.player_local[web.host_id].heal_cd > 2.0f) WriteAbilityUI({ heal_ui_pos }, { 106.0f, 354.0f });
    else if (gc.player_local[web.host_id].heal_cd < 2.0f && gc.player_local[web.host_id].heal_cd > 1.0f) WriteAbilityUI({ heal_ui_pos }, { 53.0f, 354.0f });
    else if (gc.player_local[web.host_id].heal_cd < 1.0f && gc.player_local[web.host_id].heal_cd > 0.0f) WriteAbilityUI({ heal_ui_pos }, { 0.0f, 354.0f });

    if (gc.player_local[web.host_id].roll_cd == 0.0f) WriteAbilityUI({ roll_ui_pos }, { 265.0f, 460.0f });
    else if (gc.player_local[web.host_id].roll_cd < 3.0f && gc.player_local[web.host_id].roll_cd > 2.0f) WriteAbilityUI({ roll_ui_pos }, { 106.0f, 354.0f });
    else if (gc.player_local[web.host_id].roll_cd < 2.0f && gc.player_local[web.host_id].roll_cd > 1.0f) WriteAbilityUI({ roll_ui_pos }, { 53.0f, 354.0f });
    else if (gc.player_local[web.host_id].roll_cd < 1.0f && gc.player_local[web.host_id].roll_cd > 0.0f) WriteAbilityUI({ roll_ui_pos }, { 0.0f, 354.0f });

    size_t ui_upload_size = sizeof(InstanceDataUI) * vk.active_ui;
    wgpuQueueWriteBuffer(vk.queue, vk.instance_ui_buffer.buffer, 0, vk.instance_data_ui, ui_upload_size);

    float offset = 1.5f;
    float o_auto = 0.12f;

    if (vk.dest_circle)
    {
        vk.dest_timer += vk.physics_dt;
        float mbr_opacity = 0.4f;

        float progress = (float)vk.dest_timer / 0.20f;
        if (progress > 1.0f)
        {
            progress = 1.0f;
            vk.dest_circle = false;
        }

        float current_radius = 1.0f * (1.0f - progress);

        if (gc.player_server[web.host_id].status_flags & IS_ROLLING)
        {
            if ((gc.player_local[web.host_id].queued_dest.x == 0.0f) && (gc.player_local[web.host_id].queued_dest.y == 0.0f))
            {
                mbr_opacity = 0.0f;
            }
            vk.instance_data_wire[0].max = {
                gc.player_local[web.host_id].queued_dest.x + current_radius,
                gc.player_local[web.host_id].queued_dest.y + current_radius,
                0.05f,
                0.12f
            };
            vk.instance_data_wire[0].min = {
                gc.player_local[web.host_id].queued_dest.x - current_radius,
                gc.player_local[web.host_id].queued_dest.y - current_radius,
                0.05f,
                0.0f
            };
        }
        else
        {
            if ((gc.player_local[web.host_id].dest.x == 0.0f) && (gc.player_local[web.host_id].dest.y == 0.0f))
            {
                mbr_opacity = 0.0f;
            }

            vk.instance_data_wire[0].max = {
                gc.player_local[web.host_id].dest.x + current_radius,
                gc.player_local[web.host_id].dest.y + current_radius,
                0.05f,
                0.12f
            };
            vk.instance_data_wire[0].min = {
                gc.player_local[web.host_id].dest.x - current_radius,
                gc.player_local[web.host_id].dest.y - current_radius,
                0.05f,
                0.0f
            };
        }
        vk.instance_data_wire[0].color = { 0.0f, 1.0f, 0.0f, mbr_opacity };
        vk.instance_data_wire[0].id = 1;
    }
    else
    {
        float mbr_opacity = 0.0f;

        float default_radius = 1.0f;
        vk.instance_data_wire[0].max = {
            gc.player_local[web.host_id].dest.x + default_radius,
            gc.player_local[web.host_id].dest.y + default_radius,
            0.05f,
            0.12f
        };
        vk.instance_data_wire[0].min = {
            gc.player_local[web.host_id].dest.x - default_radius,
            gc.player_local[web.host_id].dest.y - default_radius,
            0.05f,
            0.0f
        };
        vk.instance_data_wire[0].color = { 0.0f, 1.0f, 0.0f, mbr_opacity };
        vk.instance_data_wire[0].id = 1;
    }

    float ring_opacity = 0.0f;
    float ring_radius = 0.0f;
    v3 ring_color = { 1.0f, 1.0f, 1.0f };
    if (gc.input.current_key == GLFW_KEY_A)
    {
        ring_opacity = 0.4f;
        ring_radius = 12.5f;
    }
    else if (gc.input.current_key == GLFW_KEY_E)
    {
        ring_opacity = 0.4f;
        ring_radius = 17.0f;
    }
    else if (gc.input.current_key == GLFW_KEY_Q)
    {
        ring_opacity = 0.4f;
        ring_radius = 14.0f;
    }

    vk.instance_data_wire[1].max = { gc.player_local[web.host_id].pos.x + ring_radius, gc.player_local[web.host_id].pos.y + ring_radius, 2.25f, 0.0f };
    vk.instance_data_wire[1].min = { gc.player_local[web.host_id].pos.x - ring_radius, gc.player_local[web.host_id].pos.y - ring_radius, 2.25f, 0.0f };
    vk.instance_data_wire[1].color = { ring_color.x, ring_color.y, ring_color.z, ring_opacity };
    vk.instance_data_wire[1].id = 1;

    InstanceDataWire player_cylinder = MakeCylinderInstance(-10.0f, -10.0f, 0.01f, 0.8f, 4.2f, { 0.0f, 1.0f, 0.0f, 0.0f });
    InstanceDataWire enemy_cylinder = MakeCylinderInstance(-10.0f, -10.0f, 0.01f, 0.8f, 4.2f, { 1.0f, 0.0f, 0.0f, 0.0f });

    vk.instance_data_wire[2] = player_cylinder;
    vk.instance_data_wire[3] = enemy_cylinder;
    
    vk.num_cylinders = 2;
    uint32_t render_num = 4;

    gc.player_local[web.guest_id].e_spell.pos.x = gc.auto_attacks[web.guest_id + 11].pos.x;
    gc.player_local[web.guest_id].e_spell.pos.y = gc.auto_attacks[web.guest_id + 11].pos.y;
    gc.player_local[web.host_id].e_spell.pos.x = gc.auto_attacks[web.host_id + 11].pos.x;
    gc.player_local[web.host_id].e_spell.pos.y = gc.auto_attacks[web.host_id + 11].pos.y;

    gc.player_local[web.guest_id].q_spell.pos.x = gc.auto_attacks[web.guest_id + 13].pos.x;
    gc.player_local[web.guest_id].q_spell.pos.y = gc.auto_attacks[web.guest_id + 13].pos.y;
    gc.player_local[web.host_id].q_spell.pos.x = gc.auto_attacks[web.host_id + 13].pos.x;
    gc.player_local[web.host_id].q_spell.pos.y = gc.auto_attacks[web.host_id + 13].pos.y;

    for (uint32_t i = 0; i < 2; i++)
    {
        if (gc.auto_attacks[i + 11].active)
        {
            if(!gc.player_local[i].e_spell.casted)
            {
                #ifdef __EMSCRIPTEN__
                JS_PlaySound("e_cast", 1.0f);
                #endif
                gc.player_local[i].e_spell.casted = true;
            }
            vk.instance_data_wire[render_num] = MakeCylinderInstance(gc.player_local[i].e_spell.pos.x, gc.player_local[i].e_spell.pos.y,
                0.01f, 1.5f, 60.0f, { 0.0f, 0.0f, 1.0f, 0.2f });

            render_num++;
            vk.num_cylinders++;
        }
        else
        {
            gc.player_local[i].e_spell.casted = false;
        }
    }

    for (uint32_t i = 0; i < 2; i++)
    {
        if (gc.auto_attacks[i + 13].active)
        {
            if (!gc.player_local[i].q_spell.casted)
            {
                gc.player_local[i].q_spell.casted = true;
            }
            vk.instance_data_wire[render_num] = MakeCylinderInstance(gc.player_local[i].q_spell.pos.x, gc.player_local[i].q_spell.pos.y,
                0.01f, 1.5f, 2.0f, { 0.0f, 1.0f, 0.0f, 0.3f });

            render_num++;
            vk.num_cylinders++;
        }
        else
        {
            if (gc.player_server[i].status_flags & IS_Q_CLICKING)
            {
                vk.instance_data_wire[render_num] = MakeCylinderInstance(gc.player_local[i].q_spell.pos.x, gc.player_local[i].q_spell.pos.y,
                    0.01f, 1.5f, 0.01f, { 0.0f, 1.0f, 0.0f, 0.1f });

                render_num++;
                vk.num_cylinders++;
            }
            gc.player_local[i].q_spell.casted = false;
        }
    }

    for (uint32_t i = 0; i < 10; i++)
    {
        if (gc.auto_attacks[i].active)
        {
            float alpha = web.since_last_packet / (float)vk.physics_dt;
            if (alpha < 0.0f) alpha = 0.0f;
            if (alpha > 1.0f) alpha = 1.0f;

            v3 render_pos = v3_lerp(web.pos_prev_aattack[i], gc.auto_attacks[i].pos, alpha);

            float progress = gc.auto_attacks[i].dist_traveled / 10.0f;

            if (progress > 2.0f)
            {
                progress = 2.0f;
            }

            vk.instance_data_wire[render_num] = MakeSphereInstance(render_pos.x, render_pos.y, render_pos.z,
                0.25f * progress, 0.5f * progress, { 1.0f, 0.0f, 0.0f, 0.50f });
            render_num++;
        }
    }

    size_t bb_upload_size = sizeof(InstanceDataWire) * render_num;
    wgpuQueueWriteBuffer(vk.queue, vk.instance_wire_buffer.buffer, 0, vk.instance_data_wire, bb_upload_size);
}
void UpdateCamPosition(double delta)
{
    float movement = gc.cam.speed * (float)delta;

    if ((gc.input.mouse_pos.x < 30) && (gc.cam.pos.x > 5.0))
    {
        gc.cam.pos.x -= movement;
        gc.cam.look_at.x -= movement;
    }
    else if ((gc.input.mouse_pos.x > win.extent_x - 30.0f) && (gc.cam.pos.x < 45.0f))
    {
        gc.cam.pos.x += movement;
        gc.cam.look_at.x += movement;
    }
    if ((gc.input.mouse_pos.y < 30) && (gc.cam.pos.y < 30.0f))
    {
        gc.cam.pos.y += movement;
        gc.cam.look_at.y += movement;
    }
    else if ((gc.input.mouse_pos.y > win.extent_y - 30) && (gc.cam.pos.y > -10.0f))
    {
        gc.cam.pos.y -= movement;
        gc.cam.look_at.y -= movement;
    }

    if (gc.input.spacebar.ended_down)
    {
        gc.cam.pos = { gc.player_local[web.host_id].pos.x, gc.player_local[web.host_id].pos.y - 15.0f, 60.0f };
        gc.cam.look_at = { gc.player_local[web.host_id].pos.x, gc.player_local[web.host_id].pos.y + 1.0f, 1.0f };
    }

    gc.input.ray.position = { gc.cam.pos };
}
void UpdateLocal()
{
    if (gc.player_server[web.host_id].status_flags & IS_DEAD)
    {
        gc.player_local[web.host_id].pos = gc.player_local[web.host_id].origin;

        gc.player_local[web.host_id].moving = false;
        gc.player_local[web.host_id].a_clicking = false;
        gc.player_local[web.host_id].e_casting = false;
        gc.player_local[web.host_id].q_casting = false;
        gc.player_local[web.host_id].rolling = false;
        gc.player_local[web.host_id].queued_move = false;
        gc.player_local[web.host_id].roll_frames = 0;

        return;
    }

    float server_x = gc.player_server[web.host_id].x;
    float server_y = gc.player_server[web.host_id].y;

    #ifndef __EMSCRIPTEN__
    server_x = gc.player_local[web.host_id].pos.x;
    server_y = gc.player_local[web.host_id].pos.y;
    #endif

    if (gc.player_server[web.host_id].status_flags & IS_ROOTED)
    {
        gc.player_local[web.host_id].moving = false;
        gc.player_local[web.host_id].rolling = false;
    }

    if (gc.player_local[web.host_id].rolling)
    {
        uint32_t movement_cutoff = 2;

        if (gc.player_local[web.host_id].roll_frames > 0)
        {
            gc.player_local[web.host_id].roll_frames--;

            if (gc.player_local[web.host_id].roll_frames >= movement_cutoff)
            {
                gc.player_local[web.host_id].pos += gc.player_local[web.host_id].roll_speed * gc.player_local[web.host_id].mov;
            }
        }
        if (gc.player_local[web.host_id].roll_frames == 0)
        {
            gc.player_local[web.host_id].rolling = false;

            if (gc.player_local[web.host_id].queued_move)
            {
                gc.player_local[web.host_id].dest = gc.player_local[web.host_id].queued_dest;

                float dx = gc.player_local[web.host_id].dest.x - gc.player_local[web.host_id].pos.x;
                float dy = gc.player_local[web.host_id].dest.y - gc.player_local[web.host_id].pos.y;
                float dist_sq = dx * dx + dy * dy;
                if (dist_sq <= 1e-12f)
                {
                    gc.player_local[web.host_id].moving = false;
                    gc.player_local[web.host_id].mov = {};
                }
                else
                {
                    gc.player_local[web.host_id].mov.x = dx;
                    gc.player_local[web.host_id].mov.y = dy;
                    gc.player_local[web.host_id].mov = v3_normalize(gc.player_local[web.host_id].mov);

                    gc.player_local[web.host_id].angle = atan2f(gc.player_local[web.host_id].mov.y, gc.player_local[web.host_id].mov.x);

                    gc.player_local[web.host_id].moving = true;
                    gc.player_local[web.host_id].queued_move = false;
                }
            }
            else
            {
                gc.player_local[web.host_id].moving = false;
            }
        }
    }
    else if (gc.player_local[web.host_id].moving)
    {
        float dx = gc.player_local[web.host_id].dest.x - gc.player_local[web.host_id].pos.x;
        float dy = gc.player_local[web.host_id].dest.y - gc.player_local[web.host_id].pos.y;
        float dist = (dx * dx) + (dy * dy);
        float step_x = {};
        float step_y = {};
        float mov_sq = {};

        if (gc.player_server[web.host_id].status_flags & IS_D_CLICKING)
        {
            step_x = gc.player_local[web.host_id].heal_speed * gc.player_local[web.host_id].mov.x;
            step_y = gc.player_local[web.host_id].heal_speed * gc.player_local[web.host_id].mov.y;
        }
        else
        {
            step_x = gc.player_local[web.host_id].speed * gc.player_local[web.host_id].mov.x;
            step_y = gc.player_local[web.host_id].speed * gc.player_local[web.host_id].mov.y;
        }

        mov_sq = (step_x * step_x) + (step_y * step_y);

        if (dist > mov_sq)
        {
            gc.player_local[web.host_id].pos.x += step_x;
            gc.player_local[web.host_id].pos.y += step_y;
        }
        else
        {
            gc.player_local[web.host_id].moving = false;
        }
    }
    else
    {
    }

    #ifdef __EMSCRIPTEN__
    float error_x = server_x - gc.player_local[web.host_id].pos.x;
    float error_y = server_y - gc.player_local[web.host_id].pos.y;
    float error_sq = (error_x * error_x) + (error_y * error_y);

    if (error_sq > 1.0f)    
    {
        gc.player_local[web.host_id].pos.x = server_x;
        gc.player_local[web.host_id].pos.y = server_y;
    }
    else if (error_sq > 0.0001f)
    {
        float correction_alpha = 1.0f - expf(-25.0f * vk.physics_dt);

        gc.player_local[web.host_id].pos.x += error_x * correction_alpha;
        gc.player_local[web.host_id].pos.y += error_y * correction_alpha;
    }
    #endif
}
void UpdateLocalCDs()
{
    if (gc.player_local[web.host_id].roll_cd > 0.0f)
    {
        gc.player_local[web.host_id].roll_cd -= vk.physics_dt;
        if (gc.player_local[web.host_id].roll_cd < 0.0f)
        {
            gc.player_local[web.host_id].roll_cd = 0.0f;
        }
    }

    if (gc.player_local[web.host_id].heal_cd > 0.0f)
    {
        gc.player_local[web.host_id].heal_cd -= vk.physics_dt;
        if (gc.player_local[web.host_id].heal_cd < 0.0f)
        {
            gc.player_local[web.host_id].heal_cd = 0.0f;
        }
    }

    if (gc.player_local[web.host_id].q_spell.cd > 0.0f)
    {
        gc.player_local[web.host_id].q_spell.cd -= vk.physics_dt;
        if (gc.player_local[web.host_id].q_spell.cd < 0.0f)
        {
            gc.player_local[web.host_id].q_spell.cd = 0.0f;
        }
    }

    if (gc.player_local[web.host_id].e_spell.cd > 0.0f)
    {
        gc.player_local[web.host_id].e_spell.cd -= vk.physics_dt;
        if (gc.player_local[web.host_id].e_spell.cd < 0.0f)
        {
            gc.player_local[web.host_id].e_spell.cd = 0.0f;
        }
    }

    if (gc.player_local[web.host_id].inst_heal_cd > 0.0f)
    {
        gc.player_local[web.host_id].inst_heal_cd -= vk.physics_dt;
        if (gc.player_local[web.host_id].inst_heal_cd < 0.0f)
        {
            gc.player_local[web.host_id].inst_heal_cd = 0.0f;
        }
    }
}
void UpdateEnemy()
{
    #ifndef __EMSCRIPTEN__
    gc.player_server[web.guest_id].x = gc.player_local[web.host_id].pos.x - 5.0f;
    gc.player_server[web.guest_id].y = gc.player_local[web.host_id].pos.y - 5.0f;
    #endif

    if (gc.player_server[web.guest_id].status_flags & IS_DEAD)
    {
        gc.player_local[web.guest_id].pos = gc.player_local[web.guest_id].origin;

        return;
    }

    gc.player_local[web.guest_id].pos.x = gc.player_server[web.guest_id].x;
    gc.player_local[web.guest_id].pos.y = gc.player_server[web.guest_id].y;
    gc.player_local[web.guest_id].dest.x = gc.player_server[web.guest_id].dx;
    gc.player_local[web.guest_id].dest.y = gc.player_server[web.guest_id].dy;

    float dx = gc.player_local[web.guest_id].dest.x - gc.player_local[web.guest_id].pos.x;
    float dy = gc.player_local[web.guest_id].dest.y - gc.player_local[web.guest_id].pos.y;
    float moved_dist_sq = (dx * dx) + (dy * dy);

    gc.player_local[web.guest_id].angle = atan2f(dy, dx);

    if (moved_dist_sq > 0.0001f)
    {
        float len = sqrtf(moved_dist_sq);

        gc.player_local[web.guest_id].mov.x = dx / len;
        gc.player_local[web.guest_id].mov.y = dy / len;
    }
}
void CheckMouseHover()
{
    static uint32_t current_cursor_state = 0;
    uint32_t new_cursor_state = 0;

    gc.input.ray.direction = RayCast(gc.input.mouse_pos.x, gc.input.mouse_pos.y,
        gc.cam.view, gc.cam.proj, (float)win.extent_x, (float)win.extent_y);
    gc.player_local[web.guest_id].cylinder.pos = { gc.player_local[web.guest_id].pos };
    gc.input.collision = GetRayCylinder(gc.input.ray, gc.player_local[web.guest_id].cylinder);
    if (!gc.input.collision.hit)
    {
        vk.hovering = false;

        ModelMeshes model = vk.model_meshes[1];
        if (vk.indirect_cmds[vk.active_commands].index_count != 0)
        {
            for (uint32_t i = 0; i < model.submesh_count; ++i)
            {
                DrawIndexedIndirectCommand cmd{};
                vk.indirect_cmds[vk.active_commands + i] = cmd;
            }

            uint64_t gpu_byte_offset = vk.active_commands * sizeof(DrawIndexedIndirectCommand);
            size_t instance_upload_size = model.submesh_count * sizeof(DrawIndexedIndirectCommand);
            wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, gpu_byte_offset,
                &vk.indirect_cmds[vk.active_commands], instance_upload_size);
        }
    }
    else
    {
        vk.hovering = true;
        new_cursor_state = 1;

        if (vk.indirect_cmds[vk.active_commands].index_count == 0)
        {
            ModelMeshes model = vk.model_meshes[1];
            for (uint32_t i = 0; i < model.submesh_count; ++i)
            {
                uint32_t index = model.submesh_index + i;

                DrawIndexedIndirectCommand cmd{};
                cmd.index_count = vk.meshes_alloc[index].index_count;
                cmd.instance_count = 1;
                cmd.first_index = vk.meshes_alloc[index].first_index;
                cmd.vertex_offset = vk.meshes_alloc[index].vertex_offset;
                cmd.first_instance = model.base_instance + 1;

                vk.indirect_cmds[vk.active_commands + i] = cmd;
            }

            uint64_t gpu_byte_offset = vk.active_commands * sizeof(DrawIndexedIndirectCommand);
            size_t instance_upload_size = model.submesh_count * sizeof(DrawIndexedIndirectCommand);
            wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, gpu_byte_offset,
                &vk.indirect_cmds[vk.active_commands], instance_upload_size);
        }
    }

#ifdef __EMSCRIPTEN__
    if (new_cursor_state != current_cursor_state)
    {
        current_cursor_state = new_cursor_state;

        if (current_cursor_state == 0)
        {
            SetWebCursor("cursor.png");
        }
        else if (current_cursor_state == 1)
        {
            SetWebCursor("cursor_red.png");
        }
    }
#endif
}
void Render()
{
    //texture view
    WGPUSurfaceTexture surface_tex = {};
    WGPUTextureView texture_view = AcquireNextFrameView(&surface_tex);

    if (texture_view == nullptr)
    {
        std::cerr << "failed to acquire surface texture." << std::endl;
        return;
    }

    //cmd encoder
    WGPUCommandEncoder encoder = BeginCMDbuffer();

    //render pass
    WGPURenderPassColorAttachment color_attachment = {};
    color_attachment.view = texture_view;
    color_attachment.resolveTarget = nullptr;
    color_attachment.loadOp = WGPULoadOp_Clear;
    color_attachment.storeOp = WGPUStoreOp_Store;
    color_attachment.clearValue = WGPUColor{ 0.0, 0.0, 0.0, 1.0 };
    color_attachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;

    WGPURenderPassDepthStencilAttachment depth_attachment = {};
    depth_attachment.view = vk.depth_image.view;
    depth_attachment.depthClearValue = 1.0f;
    depth_attachment.depthStoreOp = WGPUStoreOp_Store;
    depth_attachment.depthLoadOp = WGPULoadOp_Clear;

    depth_attachment.depthStoreOp = WGPUStoreOp_Store;
    WGPURenderPassDescriptor render_desc = {};
    render_desc.colorAttachmentCount = 1;
    render_desc.colorAttachments = &color_attachment;
    render_desc.depthStencilAttachment = &depth_attachment;
    render_desc.timestampWrites = nullptr;

    WGPURenderPassEncoder render_pass = wgpuCommandEncoderBeginRenderPass(encoder, &render_desc);

    if (vk.active_commands > 0)
    {
        wgpuRenderPassEncoderSetIndexBuffer(render_pass, vk.index_buffer.buffer, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
        wgpuRenderPassEncoderSetVertexBuffer(render_pass, 0, vk.vertex_buffer.buffer, 0, WGPU_WHOLE_SIZE);
        wgpuRenderPassEncoderSetBindGroup(render_pass, 0, vk.global_bg, 0, nullptr);

        wgpuRenderPassEncoderSetPipeline(render_pass, vk.plane_pipeline);
        wgpuRenderPassEncoderDrawIndexedIndirect(render_pass, vk.indirect_buffer.buffer, 0);

        if (vk.hovering) //currently only filling the first submesh in the hovered object, probably fine
        {
            wgpuRenderPassEncoderSetPipeline(render_pass, vk.outline_pipeline);
            wgpuRenderPassEncoderDrawIndexedIndirect(render_pass, vk.indirect_buffer.buffer, (vk.active_commands * sizeof(DrawIndexedIndirectCommand)));
        }

        wgpuRenderPassEncoderSetPipeline(render_pass, vk.object_pipeline);
        for (uint32_t i = 1; i < vk.active_commands; i++)
        {
            wgpuRenderPassEncoderDrawIndexedIndirect(render_pass, vk.indirect_buffer.buffer, (i * sizeof(DrawIndexedIndirectCommand)));
        }
    }

    if ((vk.num_boxes > 0) || (vk.num_circles > 0) || (vk.num_cylinders > 0) || (vk.num_spheres > 0))
    {
        wgpuRenderPassEncoderSetPipeline(render_pass, vk.wire_pipeline);
        if (vk.num_boxes > 0)
        {
            wgpuRenderPassEncoderDraw(render_pass, 24, vk.num_boxes, 0, 0);
        }
        if (vk.num_circles > 0)
        {
            wgpuRenderPassEncoderDraw(render_pass, 36, vk.num_circles, 0, vk.num_boxes);
        }
        if (vk.num_cylinders > 0)
        {
            wgpuRenderPassEncoderDraw(render_pass, 192, vk.num_cylinders, 0, vk.num_boxes + vk.num_circles);
        }
        vk.num_spheres = gc.active_autos;
        if (vk.num_spheres > 0)
        {
            wgpuRenderPassEncoderDraw(render_pass, 768, vk.num_spheres, 0, 2 + vk.num_cylinders);
        }
    }

    if (vk.active_ui > 0)
    {
        wgpuRenderPassEncoderSetPipeline(render_pass, vk.ui_pipeline);
        wgpuRenderPassEncoderDraw(render_pass, 6, vk.active_ui, 0, 0);
    }

    wgpuRenderPassEncoderEnd(render_pass);
    wgpuRenderPassEncoderRelease(render_pass);

    WGPUCommandBuffer command = EndCMDBuffer(encoder);
    SubmitCMD(command);

#ifndef __EMSCRIPTEN__
    wgpuSurfacePresent(vk.surface);
#endif

    wgpuTextureViewRelease(texture_view);
    wgpuTextureRelease(surface_tex.texture);
}

void UpdateGame(double delta)
{
    static bool cam_init = false;
    if (!cam_init)
    {
        if (web.host_id == 0)
        {
            gc.cam.pos = { 15.0f, 0.0f, 60.0f };
            gc.cam.look_at = { 15.0f, 16.0f, 1.0f };
        }
        else
        {
            gc.cam.pos = { 35.0f, 20.0f, 60.0f };
            gc.cam.look_at = { 35.0f, 36.0f, 1.0f };
        }
        cam_init = true;
    }
    vk.accumulator += delta;

    while (vk.accumulator >= vk.physics_dt)
    {
        UpdateLocal();
        UpdateLocalCDs();
        UpdateEnemy();
        vk.accumulator -= vk.physics_dt;
    }
    CheckMouseHover();
    EvaluateAnimations(delta);

    CalculateBones(&gc.player_local[web.host_id]);
    CalculateBones(&gc.player_local[web.guest_id]);
    UploadBonesGPU(&gc.player_local[web.host_id]);
    UploadBonesGPU(&gc.player_local[web.guest_id]);

    web.since_last_packet += delta;
    UpdateCamPosition(delta);
    UploadGPU();

    Render();

    double work_end = glfwGetTime();
    double true_cpu_ms = (work_end - vk.last_time) * 1000.0;

    static double print_timer = 0.0;
    print_timer += delta;
    if (print_timer >= 1.0)
    {
        double current_fps = 1000.0 / true_cpu_ms;
        printf("%.2f\n", vk.last_time);
        //printf("%.2f cpu ms | %.1f FPS\n", true_cpu_ms, current_fps);
        print_timer -= 1.0;
    }
}
