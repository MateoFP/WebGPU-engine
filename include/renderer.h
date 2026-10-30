#pragma once
#include <webgpu/webgpu.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <vector> 
#include "include/ufbx.h"
#include "include/mateo_math.h"

#define MAX_INSTANCES       200
#define MAX_INSTANCES_WIRE  200
#define MAX_INSTANCES_UI    100
#define MAX_INDIRECT_CMDS   100
#define MAX_TEXTURES        20
#define MAX_BONES           256

#define ArrayCount(Array) (sizeof(Array) / sizeof(Array[0]))

struct BakedBoneFrame 
{
    std::vector<mat4> bone_matrices; 
};
struct BakedAnimation 
{
    std::vector<BakedBoneFrame> frames;
    double duration = 0.0;
};
struct BoundingBox
{
    v3 max;
    v3 min;
};
struct Camera
{
    mat4 model;
    mat4 view;
    mat4 proj;
    v3 pos;
    v3 look_at;
    float speed;
};
struct Ray
{
    v3 position;
    v3 direction;
};
struct RayCollision
{
    bool hit;
    float distance;
    v3 point;
    v3 normal;
};
struct ButtonState
{
    uint32_t half_transition_count;
    bool ended_down;
    bool pressed;
};
struct Input
{
    RayCollision collision = {};
    Ray ray = {};
    v2 mouse_pos = {};

    union
    {
        ButtonState buttons[2];
        struct
        {
            ButtonState spacebar;
            ButtonState a;
        };
    };
};
struct QState
{
    bool active;
    v3 pos;
    v3 dest;
    v3 mov;
    float speed;
    BoundingBox bb;
    float size;          
    float timer;       
    float cd;
};
struct Autos
{
    v3 position;
    v3 destination;
    v3 movement;
    float speed;
    BoundingBox bb;
    bool moving;
};
struct alignas(16) GUBO
{
    mat4 projView;
    v2 player_dest;
    v2 window;
    float time;
    float time_rb;
    float time_a;
    uint32_t debug;
};
struct DrawIndexedIndirectCommand
{
    uint32_t index_count;
    uint32_t instance_count;
    uint32_t first_index;
    int32_t vertex_offset;
    uint32_t first_instance;
};
struct Submesh
{
    uint32_t first_index;
    uint32_t index_count;
    int32_t  vertex_offset;
};
struct ModelMeshes
{
    ufbx_scene* anim_scene;
    ufbx_scene* scene;
    ufbx_anim* animation[8];
    BakedAnimation baked_animations[8];
    ufbx_mesh* mesh;

    uint32_t submesh_index;
    uint32_t submesh_count;
    uint32_t active_instances;
    uint32_t base_instance;
    uint32_t max_instances;
    std::string name;
};
struct InstanceData
{
    mat4 matrix;
    uint32_t id;
    uint32_t skinned;
    uint32_t bone_offset;
    uint32_t pad;
    v4 color;
};
struct InstanceDataUI
{
    v2 uv;
    v2 size;
    v2 pos;
};
struct InstanceDataWire
{
    v4 max;
    v4 min;
    v4 color;
    uint32_t id;
    uint32_t pad[3];
};
struct Entity
{
    v3 render_pos;
    v3 pos_prev;
    v3 pos_curr;
    v3 dest;
    v3 movement;
    v3 origin;
    bool moving;
    float angle;
    float speed;
    BoundingBox bb;
    Autos autos;

    ModelMeshes* model_mesh;
    std::vector<mat4> bones_data;
    std::vector<mat4> prev_bones;
    std::vector<mat4> curr_bones;
    InstanceData instance_data;

    uint32_t current_anim_id = 0;
    double anim_time = 0.0;
    float anim_speed = 1.0f;
    bool is_looping = true;
    bool targeting = false;

    float trigger_time = 0.3f;
    bool triggered_this_loop = false;

    float cast_time = 0.0f;
    bool casted = false;

    float blend_weight = 1.0f;    
    float blend_duration = 0.07f;
    uint32_t prev_anim_id = 0;
    double prev_anim_time = 0.0;

    float hp = 100.0f;

    float roll_cd = 0.0f;
    float heal_cd = 0.0f;

    QState q_spell;
};
struct Vertex
{
    v3 pos;
    v2 uv;
    float weights[4];
    uint32_t joints[4];
    v3 normals;
};
struct Buffer
{
    WGPUBuffer buffer;
    uint64_t size;
};
struct Image
{
    WGPUTexture tex;
    WGPUTextureView view;
};
struct PipelineInfo
{
    WGPUBlendState                  blend_state;
    WGPUOptionalBool                depthWriteEnabled;
    WGPUPrimitiveTopology           topology;
    WGPUCompareFunction             depthCompare;
    WGPUCullMode                    cullMode;

    uint32_t                        vertex_buffer_count;
    WGPUVertexBufferLayout          vertex_buffer_layout;
    WGPUVertexAttribute             vertex_attributes[5];
};
struct WindowContext
{
    int x;
    int y;
    int extent_x;
    int extent_y;
    GLFWwindow* handle;
    bool focused;
};
struct EngineContext
{
    WGPUInstance instance = nullptr;
    WGPUDevice device = nullptr;
    WGPUQueue queue = nullptr;
    WGPUAdapter adapter = nullptr;
    WGPUSurface surface = nullptr;
    bool adapter_request = false;
    bool device_request = false;
    WGPUTextureFormat surface_format;

    WGPURenderPipeline plane_pipeline;
    WGPURenderPipeline object_pipeline;
    WGPURenderPipeline ui_pipeline;
    WGPURenderPipeline wire_pipeline;
    WGPURenderPipeline outline_pipeline;

    WGPUPipelineLayout              global_pipeline_layout;
    WGPUBindGroup                   global_bg;

    std::vector<mat4>               bones_data;
    std::vector<Vertex>             vertex_data;
    std::vector<uint32_t>           index_data;
    std::vector<ModelMeshes>	    model_meshes;
    std::vector<Submesh>		    meshes_alloc;
    DrawIndexedIndirectCommand      indirect_cmds[MAX_INDIRECT_CMDS];
    InstanceData                    instance_data[MAX_INSTANCES];
    InstanceDataUI                  instance_data_ui[MAX_INSTANCES_UI];
    InstanceDataWire                instance_data_wire[MAX_INSTANCES_WIRE];
    uint32_t                        map_data[169] =
    {
        3,3,2,2,2,2,2,2,2,2,2,2,2,
        3,1,1,1,0,0,0,0,0,0,0,0,2,
        2,1,1,1,1,0,0,0,0,0,0,0,2,
        2,1,1,1,1,1,0,0,0,0,0,0,2,
        2,0,1,1,1,1,1,0,0,0,0,0,2,
        2,0,0,1,1,1,1,1,0,0,0,0,2,
        2,0,0,0,1,1,1,1,1,0,0,0,2,
        2,0,0,0,0,1,1,1,1,1,0,0,2,
        2,0,0,0,0,0,1,1,1,1,1,0,2,
        2,0,0,0,0,0,0,1,1,1,1,1,2,
        2,0,0,0,0,0,0,0,1,1,1,1,2,
        2,0,0,0,0,0,0,0,0,1,1,1,3,
        2,2,2,2,2,2,2,2,2,2,2,3,3,
    };

    uint32_t active_commands = 0;
    uint32_t active_instances = 0;
    uint32_t active_ui = 0;
    uint32_t total_submesh_count = 0;
    uint32_t hovering = 0;

    Buffer vertex_buffer;
    Buffer index_buffer;
    Buffer instance_buffer;
    Buffer instance_ui_buffer;
    Buffer instance_wire_buffer;
    Buffer gubo_buffer;
    Buffer indirect_buffer;
    Buffer map_buffer;
    Buffer bones_buffer;

    Image depth_image;
    Image tex_array;
    WGPUSampler linear_sampler;

    double accumulator = {};
    float physics_dt = 1.0f / 60.0f;
    double frame_delta = physics_dt;
    double last_time = 0.0;

    uint32_t num_boxes = 4;
    uint32_t num_circles = 2;

    bool dest_circle = false;
    double dest_timer = 0.0;
    float dest_radius = 1.0f;
};
struct GameContext
{
    bool paused = true;
};
struct WebContext
{
    bool Connected = false;
    uint8_t local_id;
    uint8_t enemy_id;
    bool has_match_started = false;
    float raw_ping;

    float since_last_packet = 0.0f;
    float server_tick = 0.01666667f;
};

extern EngineContext vk;
extern WindowContext win;
extern GameContext gc;
extern GUBO gubo;
extern Input input;
extern Camera cam;
extern Entity player[2];
extern BoundingBox world_box;

extern const char* plane_shader;
extern const char* object_shader;
extern const char* ui_shader;
extern const char* wire_shader;
extern const char* outline_shader;

void InitWorld();
void InitVk();
void UpdateGame(float delta);
void Render();

#pragma pack(push, 1)
struct WorldStateHeader
{
    uint8_t opcode;
    uint32_t server_tick;
    uint8_t player_count;
};
struct ServerPlayerState
{
    uint8_t player_id;
    float x, y;
    float dx, dy;
    float qx, qy, qz;
    float hp;
    uint8_t status_flags;
};
#pragma pack(pop)

extern WebContext web;
extern ServerPlayerState player_states[2];
extern const char* yellow;
extern const char* red;

#ifdef __EMSCRIPTEN__

extern "C"
{
    void JS_InitAudio();
    void JS_LoadSound(const char* url_ptr, const char* name_ptr);
    void JS_PlaySound(const char* name_ptr, float volume);
    void JS_PlayMusic(const char* name_ptr, float volume);
    bool JS_IsSoundLoaded(const char* name_ptr);
    void JS_ConnectToServer();
    void JS_ShowLobbyLink(const char* code_ptr);
    void JS_StartLobby();
    void JS_SendInput(float x, float y, uint8_t action_key, uint8_t key_flags, uint8_t target_id);
    void JS_Ping(double current_time);
    void JS_InitPage();
    void JS_CloseSocket();
    void JS_PresentError(const char* error_msg, const char* msg_color);

void FocusCanvas();
void SetCursor(const char* path);
void OnEstablishedConnection();
void OnLostConnection();
void OnReceiveServerPacket(uint8_t* data, size_t byte_length);
void StartLobby();
void ProcessServerState(uint8_t* data, size_t len);
void SetLocalID(uint8_t local_id);
}

#endif 
