#pragma once
#include <webgpu/webgpu.h>
#include <GLFW/glfw3.h>
#include <vector> 
#include "include/ufbx.h"
#include "include/mateo_math.h"
#include "include/web.h"

#define MAX_INSTANCES       200
#define MAX_INSTANCES_WIRE  200
#define MAX_INSTANCES_UI    100
#define MAX_INDIRECT_CMDS   100
#define MAX_TEXTURES        20
#define MAX_BONES           256

#define ArrayCount(Array) (sizeof(Array) / sizeof(Array[0]))

enum ActionKeys : uint8_t
{
    KEY_A = 1,
    KEY_S = 2,
    MBR = 3,
    MBL = 4,
    KEY_F = 5,
    KEY_D = 6,
    KEY_Q = 7,
    KEY_E = 8,
    KEY_R = 9,
};
enum KeyFlags : uint8_t
{
    PRESSED = 1,
    RELEASED = 2,
};
enum StatusFlags : uint32_t
{
    IS_DEAD = 1 << 0,
    IS_MOVING = 1 << 1,
    IS_A_CLICKING = 1 << 2,
    IS_ROLLING = 1 << 3,
    IS_HEALING = 1 << 4,    //irrelevant
    IS_E_CLICKING = 1 << 5,
    IS_R_CLICKING = 1 << 6, //irrelevant
    IS_D_CLICKING = 1 << 7, 
    IS_Q_CLICKING = 1 << 8,
    IS_ROOTED = 1 << 9,
};

struct BakedBoneFrame 
{
    std::vector<mat4> bone_matrices; 
};
struct BakedAnimation 
{
    std::vector<BakedBoneFrame> frames;
    double duration = 0.0;
};
struct Cylinder 
{
    v3 pos;   
    float r;   
    float h;  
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
    uint8_t current_key;

    union
    {
        ButtonState buttons[3];
        struct
        {
            ButtonState spacebar;
            ButtonState a;
            ButtonState e;
        };
    };
};
struct alignas(16) GUBO
{
    mat4 projView;
    v2 player_dest;
    v2 window;
    double time;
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
    ufbx_anim* animation[12];
    BakedAnimation baked_animations[12];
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
struct E_spell
{
    v3 pos;
    float counter;
    float cd;
    bool casted;
};
struct Q_spell
{
    v3 pos;
    float counter;
    float cd;
    bool casted;
};
struct Entity
{
    E_spell e_spell;
    Q_spell q_spell;

    Cylinder cylinder;

    v3 queued_dest;
    bool queued_move;

    v3 pos;
    v3 dest;
    v3 mov;
    v3 origin;

    float angle;
    float roll_speed;
    float speed;
    float heal_speed;

    bool rolling;
    bool moving;
    bool a_clicking;
    bool e_casting;
    bool q_casting;

    uint32_t human_mesh_index;
    std::vector<mat4> bones_data;
    std::vector<mat4> prev_bones;
    std::vector<mat4> curr_bones;
    InstanceData instance_data;

    uint32_t current_anim_id = 0;
    double anim_time = 0.0;
    float anim_speed = 1.0f;
    bool is_looping = true;
    bool targeting = false;

    float trigger_time = 0.25f;
    bool triggered_this_loop = false;

    float blend_weight = 1.0f;    
    float blend_duration = 0.07f;
    uint32_t prev_anim_id = 0;
    double prev_anim_time = 0.0;

    float hp = 100.0f;

    float roll_cd = 0.0f;
    float heal_cd = 0.0f;
    float inst_heal_cd = 0.0f;

    uint32_t roll_frames = 0;
    uint32_t all_roll_frames = 0;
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
    double physics_dt = 1.0 / 60.0;
    double frame_delta = physics_dt;
    double last_time = 0.0;

    uint32_t num_boxes = 0;
    uint32_t num_circles = 2;
    uint32_t num_cylinders = 2;
    uint32_t num_spheres = 0;

    bool dest_circle = false;
    double dest_timer = 0.0;
    float dest_radius = 1.0f;
};
struct WebContext
{
    bool Connected = false;
    uint8_t host_id;
    uint8_t guest_id;
    bool has_match_started = false;
    float raw_ping;

    float since_last_packet = 0.0f;
    float server_tick = 0.01666667f;

    v3 pos_prev_aattack[50];
};
#pragma pack(push, 1)
struct AAttack
{
    v3 origin;
    v3 pos;
    v3 mov;
    float dist_traveled;
    float speed;
    float active;
    uint32_t player_id;
};
struct WorldStateHeader
{
    uint8_t opcode;
    uint32_t server_tick;
    uint8_t player_count;
    AAttack aattacks_server[50];
    uint32_t aattacks_count;
};
struct ServerPlayerState
{
    uint8_t player_id;
    float x, y;
    float dx, dy;
    float qx, qy, qz;
    float hp;
    uint32_t status_flags;
};
#pragma pack(pop)
struct GameContext
{
    bool paused = true;
    uint32_t active_autos = 0;
    GUBO gubo;
    Input input;
    Camera cam;
    Entity player_local[2];
    BoundingBox world_box;
    ServerPlayerState player_server[2];
    AAttack auto_attacks[50];
};

extern EngineContext vk;
extern WindowContext win;
extern GameContext gc;
extern WebContext web;

extern const char* yellow;
extern const char* red;

extern const char* plane_shader;
extern const char* object_shader;
extern const char* ui_shader;
extern const char* wire_shader;
extern const char* outline_shader;

v3 RayCast(double xpos, double ypos, mat4 view, mat4 projection, float width, float height);
RayCollision GetRayCollisionBox(Ray ray, BoundingBox box);
RayCollision GetRayCylinder(Ray ray, Cylinder cyl);
RayCollision GetRayCollisionAttackPlane(Ray ray);

mat4 TSR(v3 translate, float scale, float angle);
void UpdateStatic();

void ConfigSurface();

void PrintString(WGPUStringView sv);
void DeviceCallback(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message, void* userdata1, void* userdata2);
void AdapterCallback(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void* userdata1, void* userdata2);
void QueueCallback(WGPUQueueWorkDoneStatus status, WGPUStringView message, void* userdata1, void* userdata2);
void MappedCallback(WGPUMapAsyncStatus status, WGPUStringView message, void* userdata1, void* userdata2);
void ErrorCallback(WGPUDevice const* device, WGPUErrorType type, WGPUStringView message, void* userdata1, void* userdata2);

WGPUCommandEncoder BeginCMDbuffer();
WGPUCommandBuffer EndCMDBuffer(WGPUCommandEncoder encoder);
void SubmitCMD(WGPUCommandBuffer command);

WGPUTexture CreateTextureArray(uint32_t resolution);
void UploadTextureLayer(uint32_t tex_id, uint32_t width, uint32_t height, uint32_t mip_level, const uint8_t* raw_pixels);
void LoadTexture(const char* path, uint32_t tex_id);
void LoadTextures();

PipelineInfo CreatePipelineInfo(uint32_t opaque, uint32_t v_buffer_count, WGPUOptionalBool write, WGPUPrimitiveTopology topology,
    WGPUCompareFunction compare, WGPUCullMode cull_mode);
WGPURenderPipeline CreatePipeline(const char* shaderSource, PipelineInfo pipeline_info);

WGPUBindGroupLayout CreateBindGroupsLayout();
WGPUBindGroup CreateBindGroups(WGPUBindGroupLayout layout);

WGPUBuffer CreateBuffer(WGPUBufferUsage flags, uint64_t size);
WGPUBuffer CreateMappedBuffer(WGPUBufferUsage flags, uint64_t size, const void* initialData);
void CopyBuffer(WGPUBuffer source, WGPUBuffer dest, uint32_t size);
void InitializeBuffers();

void RecordIndirectCmds(ModelMeshes model);
void BakeModelAnimations(ModelMeshes* model_mesh);
ModelMeshes LoadModel(const char* path);
void LoadAnimations(ModelMeshes* model, const char* anim_path);
void LoadAnimationsWolf(ModelMeshes* model, const char* anim_path);
void InitModel(const char* path, uint32_t max_instances, uint32_t offset);
void InitModels();

void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
void CursorPosCallback(GLFWwindow* window, double x, double y);
void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
void FocusCallback(GLFWwindow* window, int focused);

WGPUTextureView AcquireNextFrameView(WGPUSurfaceTexture* surface_tex);

void InitVk();
void InitWorld();