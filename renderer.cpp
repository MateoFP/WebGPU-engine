#define STB_IMAGE_IMPLEMENTATION 
#define CGLTF_IMPLEMENTATION
#include <GLFW/glfw3.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <webgpu/webgpu_cpp.h>
#else
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <windows.h>
#include <webgpu/wgpu.h>
#endif
#include "include/mateo_math.h"
#include "include/font.h"
#include "include/stb_image.h"
#include "include/renderer.h"
#include "include/game.h"

EngineContext vk = {};
WindowContext win = {};
GameContext gc = {};
WebContext web = {};

const char* yellow = "#f39c12";
const char* red = "#ff4444";

v3 RayCast(double xpos, double ypos, mat4 view, mat4 projection, float width, float height)
{
    if (view.element[0][0] == 0.0f)
    {
        printf("No valid view matrix.\n");
        return { 0,0,0 };
    }

    float x = (2.0f * (float)xpos) / width - 1.0f;
    float y = 1.0f - (2.0f * (float)ypos) / height;

    v4 ray_clip = { x, y, 0.0f, 1.0f };

    mat4 invProjMatrix = mat4_inv_perspective(projection);
    v4 ray_eye = mat4_v4_linear_combine(ray_clip, invProjMatrix);

    ray_eye.z = -1.0f;
    ray_eye.w = 0.0f;

    mat4 invViewMatrix = mat4_inv_lookat(view);
    v4 inv_ray_wor = mat4_v4_linear_combine(ray_eye, invViewMatrix);

    v3 ray_wor = { inv_ray_wor.x, inv_ray_wor.y, inv_ray_wor.z };
    ray_wor = v3_normalize(ray_wor);

    return ray_wor;
}
RayCollision GetRayCollisionBox(Ray ray, BoundingBox box)
{
    RayCollision collision = { 0 };

    if (v3_dot(ray.direction, ray.direction) < 0.000001f)
    {
        printf("No valid ray.\n");
        return collision = { 0 };
    }

    float inv_dx = 1.0f / ray.direction.x;
    float inv_dy = 1.0f / ray.direction.y;
    float inv_dz = 1.0f / ray.direction.z;

    float t1 = (box.min.x - ray.position.x) * inv_dx;
    float t2 = (box.max.x - ray.position.x) * inv_dx;
    float t3 = (box.min.y - ray.position.y) * inv_dy;
    float t4 = (box.max.y - ray.position.y) * inv_dy;
    float t5 = (box.min.z - ray.position.z) * inv_dz;
    float t6 = (box.max.z - ray.position.z) * inv_dz;

    float tmin = fmaxf(fmaxf(fminf(t1, t2), fminf(t3, t4)), fminf(t5, t6));
    float tmax = fminf(fminf(fmaxf(t1, t2), fmaxf(t3, t4)), fmaxf(t5, t6));

    if (tmax < 0.0f || tmin > tmax)
    {
        collision.hit = false;
        return collision;
    }

    collision.hit = true;

    bool insideBox = (tmin < 0.0f);
    if (insideBox)
    {
        collision.distance = tmax;
    }
    else
    {
        collision.distance = tmin;
    }

    collision.point = (ray.position + (collision.distance * ray.direction));

    v3 box_center = v3_lerp(box.min, box.max, 0.5f);
    v3 box_extents = box.max - box.min;

    collision.normal = collision.point - box_center;
    collision.normal *= 2.001f;
    collision.normal = v3_divide(collision.normal, box_extents);

    collision.normal.x = roundf(collision.normal.x);
    collision.normal.y = roundf(collision.normal.y);
    collision.normal.z = roundf(collision.normal.z);
    collision.normal = v3_normalize(collision.normal);

    if (insideBox)
    {
        collision.normal = -collision.normal;
    }

    return collision;
}
RayCollision GetRayCylinder(Ray ray, Cylinder cyl)
{
    RayCollision result = { 0 };
    result.distance = 1e20f;
    result.hit = false;

    float cx = cyl.pos.x;
    float cy = cyl.pos.y;
    float cz = cyl.pos.z;
    float r = cyl.r;
    float h = cyl.h;

    float ex = ray.position.x - cx;
    float ey = ray.position.y - cy;

    float a = (ray.direction.x * ray.direction.x) + (ray.direction.y * ray.direction.y);

    if (a > 0.00001f)
    {
        float b = 2.0f * (ex * ray.direction.x + ey * ray.direction.y);
        float c = (ex * ex) + (ey * ey) - (r * r);

        float discriminant = (b * b) - (4.0f * a * c);

        if (discriminant >= 0.0f)
        {
            float sqrt_disc = sqrtf(discriminant);
            float t1 = (-b - sqrt_disc) / (2.0f * a);
            float t2 = (-b + sqrt_disc) / (2.0f * a);

            float t_vals[2] = { t1, t2 };
            for (int i = 0; i < 2; i++)
            {
                float t = t_vals[i];
                if (t > 0.001f && t < result.distance)
                {
                    float hit_z = ray.position.z + t * ray.direction.z;
                    if (hit_z >= cz && hit_z <= (cz + h))
                    {
                        result.distance = t;
                        result.hit = true;

                        result.point = {
                            ray.position.x + t * ray.direction.x,
                            ray.position.y + t * ray.direction.y,
                            hit_z
                        };

                        float hx = result.point.x - cx;
                        float hy = result.point.y - cy;
                        float len = sqrtf(hx * hx + hy * hy);
                        result.normal = { hx / len, hy / len, 0.0f };
                    }
                }
            }
        }
    }

    if (fabsf(ray.direction.z) > 0.00001f)
    {
        float t_bot = (cz - ray.position.z) / ray.direction.z;
        if (t_bot > 0.001f && t_bot < result.distance)
        {
            float px = ray.position.x + t_bot * ray.direction.x;
            float py = ray.position.y + t_bot * ray.direction.y;
            float hx = px - cx;
            float hy = py - cy;
            if ((hx * hx + hy * hy) <= (r * r))
            {
                result.distance = t_bot;
                result.hit = true;
                result.point = { px, py, cz };
                result.normal = { 0.0f, 0.0f, -1.0f };
            }
        }

        float t_top = ((cz + h) - ray.position.z) / ray.direction.z;
        if (t_top > 0.001f && t_top < result.distance)
        {
            float px = ray.position.x + t_top * ray.direction.x;
            float py = ray.position.y + t_top * ray.direction.y;
            float hx = px - cx;
            float hy = py - cy;
            if ((hx * hx + hy * hy) <= (r * r))
            {
                result.distance = t_top;
                result.hit = true;
                result.point = { px, py, cz + h };
                result.normal = { 0.0f, 0.0f, 1.0f };
            }
        }
    }

    return result;
}
RayCollision GetRayCollisionAttackPlane(Ray ray)
{
    RayCollision result = { 0 };
    result.distance = 1e20f;
    result.hit = false;

    if (fabsf(ray.direction.z) > 0.00001f)
    {
        float t = (2.5f - ray.position.z) / ray.direction.z;

        if (t > 0.001f)
        {
            result.distance = t;
            result.hit = true;
            result.point = {
                ray.position.x + t * ray.direction.x,
                ray.position.y + t * ray.direction.y,
                2.5f
            };
            result.normal = { 0.0f, 0.0f, 1.0f };
        }
    }

    return result;
}

mat4 TSR(v3 translate, float scale, float angle)
{
    mat4 result = mat4_diagonal(1.0f);

    mat4 scale_mat = mat4_scale({ scale, scale, scale });
    mat4 rotate_mat = mat4_rotate_RH(angle, { 0.0f, 0.0f, 1.0f });
    mat4 translate_mat = mat4_translate({ translate.x, translate.y, translate.z });

    result = mat4_multiply(translate_mat, mat4_multiply(rotate_mat, scale_mat));

    return result;
}
void UpdateStatic()
{
    ModelMeshes& player_models = vk.model_meshes[1];
    player_models.active_instances = 2;

    ModelMeshes& tree_models = vk.model_meshes[2];
    tree_models.active_instances = 45;

    ModelMeshes& bush_models = vk.model_meshes[3];
    bush_models.active_instances = 13;

    for (uint32_t i = 0; i < player_models.submesh_count; ++i)
    {
        vk.indirect_cmds[player_models.submesh_index + i].instance_count = player_models.active_instances;
    }

    for (uint32_t i = 0; i < tree_models.submesh_count; ++i)
    {
        vk.indirect_cmds[tree_models.submesh_index + i].instance_count = tree_models.active_instances;
    }

    for (uint32_t i = 0; i < bush_models.submesh_count; ++i)
    {
        vk.indirect_cmds[bush_models.submesh_index + i].instance_count = bush_models.active_instances;
    }

    size_t indirect_upload_size = 200 * sizeof(DrawIndexedIndirectCommand);
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, indirect_upload_size);

    vk.instance_data[0].matrix = TSR({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f);
    vk.instance_data[0].id = 1;
    vk.instance_data[0].skinned = 0;
    vk.instance_data[0].color = { 0.5f, 0.5f, 0.5f, 1.0f };

    vk.instance_data[4].matrix = TSR({ 2.59, 13.72, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[5].matrix = TSR({ 4.13, 17.66, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[6].matrix = TSR({ 3.02, 21.93, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[7].matrix = TSR({ 3.56, 26.89, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[8].matrix = TSR({ 2.64, 32.80, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[9].matrix = TSR({ 3.97, 38.02, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[10].matrix = TSR({ 3.82, 42.93, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[11].matrix = TSR({ 4.85, 46.19, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[12].matrix = TSR({ 8.09, 45.82, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[13].matrix = TSR({ 11.29, 47.33, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[14].matrix = TSR({ 14.14, 45.49, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[15].matrix = TSR({ 18.27, 47.20, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[16].matrix = TSR({ 22.20, 46.40, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[17].matrix = TSR({ 25.52, 46.19, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[18].matrix = TSR({ 28.70, 44.91, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[19].matrix = TSR({ 32.52, 45.21, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[20].matrix = TSR({ 39.61, 44.46, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[21].matrix = TSR({ 37.41, 46.65, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[22].matrix = TSR({ 46.49, 38.45, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[23].matrix = TSR({ 36.44, 45.58, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[24].matrix = TSR({ 45.78, 35.67, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[25].matrix = TSR({ 43.93, 29.83, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[26].matrix = TSR({ 46.95, 32.80, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[27].matrix = TSR({ 47.12, 29.40, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[28].matrix = TSR({ 47.06, 25.83, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[29].matrix = TSR({ 46.10, 23.43, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[30].matrix = TSR({ 43.78, 18.78, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[31].matrix = TSR({ 47.32, 20.82, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[32].matrix = TSR({ 47.14, 16.57, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[33].matrix = TSR({ 46.57, 14.28, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[34].matrix = TSR({ 44.80, 9.97, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[35].matrix = TSR({ 47.04, 6.74, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[36].matrix = TSR({ 46.36, 4.04, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[37].matrix = TSR({ 43.69, 3.04, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[38].matrix = TSR({ 41.04, 2.98, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[39].matrix = TSR({ 39.18, 4.01, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[40].matrix = TSR({ 36.80, 2.98, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[41].matrix = TSR({ 34.46, 3.68, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[42].matrix = TSR({ 32.26, 2.87, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[43].matrix = TSR({ 29.28, 3.10, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[44].matrix = TSR({ 25.94, 2.90, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[45].matrix = TSR({ 22.74, 5.27, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[46].matrix = TSR({ 22.82, 3.23, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[47].matrix = TSR({ 19.36, 3.76, 0.0f }, 3.25f, 0.0f);
    vk.instance_data[48].matrix = TSR({ 15.74, 3.32, 0.0f }, 3.25f, 0.0f);

    for (uint32_t i = 4; i < 48; i++)
    {
        vk.instance_data[i].id = 6;
        vk.instance_data[i].skinned = 0;
        vk.instance_data[i].color = { 0.5f, 0.5f, 0.5f, 1.0f };
    }

    vk.instance_data[104].matrix = TSR({ 5.02, 16.81, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[105].matrix = TSR({ 6.67, 33.53, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[106].matrix = TSR({ 10.62, 26.67, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[107].matrix = TSR({ 20.66, 42.03, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[108].matrix = TSR({ 9.83, 46.30, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[109].matrix = TSR({ 12.67, 39.49, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[110].matrix = TSR({ 35.80, 25.63, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[111].matrix = TSR({ 31.27, 5.61, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[112].matrix = TSR({ 43.98, 15.24, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[113].matrix = TSR({ 22.69, 9.57, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[114].matrix = TSR({ 34.94, 44.55, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[115].matrix = TSR({ 18.20, 34.50, 0.0f }, 0.5f, 0.0f);
    vk.instance_data[116].matrix = TSR({ 7.69, 43.24, 0.0f }, 0.5f, 0.0f);

    for (uint32_t i = 104; i < 116; i++)
    {
        vk.instance_data[i].id = 7;
        vk.instance_data[i].skinned = 0;
        vk.instance_data[i].color = { 0.5f, 0.5f, 0.5f, 0.0f };
    }

    size_t instance_upload_size = sizeof(InstanceData) * 117;
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, 0, vk.instance_data, instance_upload_size);
}

void ConfigSurface()
{
    WGPUSurfaceCapabilities caps = {};
    wgpuSurfaceGetCapabilities(vk.surface, vk.adapter, &caps);

    vk.surface_format = caps.formats[0];
    for (uint32_t i = 0; i < caps.formatCount; i++)
    {
        if (caps.formats[i] == WGPUTextureFormat_BGRA8Unorm ||
            caps.formats[i] == WGPUTextureFormat_RGBA8Unorm)
        {
            vk.surface_format = caps.formats[i];
            break;
        }
    }
    if (vk.surface_format == caps.formats[0])
    {
        printf("sRGB surface format not found. Using manual shader gamma correction.\n");
    }
    wgpuSurfaceCapabilitiesFreeMembers(caps);

    WGPUSurfaceConfiguration config = {};
    config.device = vk.device;
    config.format = vk.surface_format;
    config.usage = WGPUTextureUsage_RenderAttachment;
    config.alphaMode = WGPUCompositeAlphaMode_Opaque;
    config.presentMode = WGPUPresentMode_Fifo;
    config.width = win.extent_x;
    config.height = win.extent_y;
    config.viewFormatCount = 0;
    config.viewFormats = nullptr;

    wgpuSurfaceConfigure(vk.surface, &config);
}

void PrintString(WGPUStringView sv)
{
    if (sv.data == nullptr || sv.length == 0)
    {
        printf("null\n");
        return;
    }

    std::string_view view(sv.data, sv.length);
    std::cout << view;
}
void DeviceCallback(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message, void* userdata1, void* userdata2)
{
    if (device == nullptr)
    {
        std::cerr << "failed to find device." << std::endl;
        PrintString(message);
        return;
    }

    vk.device = device;
    vk.device_request = true;
}
void AdapterCallback(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void* userdata1, void* userdata2)
{
    if (adapter == nullptr)
    {
        std::cerr << "failed to find adapter." << std::endl;
#ifdef __EMSCRIPTEN__
        JS_CloseSocket();
        JS_PresentError("Turn on hardware/graphics acceleration.", red);
#endif
        PrintString(message);
        return;
    }

    vk.adapter = adapter;
    vk.adapter_request = true;
}
void QueueCallback(WGPUQueueWorkDoneStatus status, WGPUStringView message, void* userdata1, void* userdata2)
{
    switch (status)
    {
    case WGPUQueueWorkDoneStatus_Success:
    {
        printf("queued work successful.\n");
    } break;
    case WGPUQueueWorkDoneStatus_CallbackCancelled:
    {
        std::cerr << "callback cancelled." << std::endl;
        PrintString(message);
        std::cout << std::endl;
    } break;
    case WGPUQueueWorkDoneStatus_Error:
    {
        std::cerr << "queued work failed." << std::endl;
        PrintString(message);
        std::cout << std::endl;
    } break;
    default:
    {
        std::cout << "unknown status code: " << status << std::endl;
    } break;
    }
}
void MappedCallback(WGPUMapAsyncStatus status, WGPUStringView message, void* userdata1, void* userdata2)
{
    if (status == WGPUMapAsyncStatus_Success)
    {
        WGPUBuffer buffer = static_cast<WGPUBuffer>(userdata1);

        const void* mapped = wgpuBufferGetMappedRange(buffer, 0, 16);
        //do something

        wgpuBufferUnmap(buffer);
    }
}
void ErrorCallback(WGPUDevice const* device, WGPUErrorType type, WGPUStringView message, void* userdata1, void* userdata2)
{
    if (message.data) {
        std::string_view msg(message.data, message.length == WGPU_STRLEN ? strlen(message.data) : message.length);

        // Print to standard output (if a console window is open)
        std::cout << "[WebGPU Validation Error]: " << msg << std::endl;
    }
}

WGPUCommandEncoder BeginCMDbuffer()
{
    WGPUCommandEncoderDescriptor encoder_desc = {};
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(vk.device, &encoder_desc);
    return encoder;
}
WGPUCommandBuffer EndCMDBuffer(WGPUCommandEncoder encoder)
{
    WGPUCommandBufferDescriptor cmd_buffer_desc = {};
    WGPUCommandBuffer command = wgpuCommandEncoderFinish(encoder, &cmd_buffer_desc);
    wgpuCommandEncoderRelease(encoder);
    return command;
}
void SubmitCMD(WGPUCommandBuffer command)
{
    WGPUCommandBuffer command_buffers[] = { command };
    wgpuQueueSubmit(vk.queue, 1, command_buffers);
    wgpuCommandBufferRelease(command);
}

WGPUTexture CreateTextureArray(uint32_t resolution)
{
    WGPUTextureDescriptor desc = {};
    desc.dimension = WGPUTextureDimension_2D;
    desc.format = WGPUTextureFormat_RGBA8UnormSrgb;
    desc.size.width = resolution;
    desc.size.height = resolution;
    desc.size.depthOrArrayLayers = MAX_TEXTURES;
    desc.mipLevelCount = 10;
    desc.sampleCount = 1;
    desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;

    WGPUTexture tex_array = {};
    return tex_array = wgpuDeviceCreateTexture(vk.device, &desc);
}
void UploadTextureLayer(uint32_t tex_id, uint32_t width, uint32_t height, uint32_t mip_level,  const uint8_t* raw_pixels)
{
    WGPUTexelCopyTextureInfo dest = {};
    dest.texture = vk.tex_array.tex;
    dest.mipLevel = mip_level;
    dest.origin.x = 0;
    dest.origin.y = 0;
    dest.origin.z = tex_id;
    dest.aspect = WGPUTextureAspect_All;

    uint32_t unpadded_bytes_per_row = width * 4;
    uint32_t padded_bytes_per_row = ((unpadded_bytes_per_row) + 255) & ~255;

    WGPUTexelCopyBufferLayout layout = {};
    layout.offset = 0;
    layout.bytesPerRow = padded_bytes_per_row;
    layout.rowsPerImage = height;

    const uint8_t* upload_ptr = raw_pixels;
    uint8_t* padded_pixels = NULL;

    if (padded_bytes_per_row != unpadded_bytes_per_row)
    {
        padded_pixels = (uint8_t*)malloc(padded_bytes_per_row * height);
        for (uint32_t y = 0; y < height; ++y)
        {
            memcpy(padded_pixels + y * padded_bytes_per_row, raw_pixels + y * unpadded_bytes_per_row, unpadded_bytes_per_row);
        }
        upload_ptr = padded_pixels;
    }

    WGPUExtent3D extent = {};
    extent.width = width;
    extent.height = height;
    extent.depthOrArrayLayers = 1;

    wgpuQueueWriteTexture(vk.queue, &dest, upload_ptr, padded_bytes_per_row * height, &layout, &extent);

    if (padded_pixels != NULL)
    {
        free(padded_pixels);
    }
}
void LoadTexture(const char* path, uint32_t tex_id)
{
    int w, h, c;
    stbi_uc* pixels = stbi_load(path, &w, &h, &c, 4);

    if (pixels == NULL)
    {
        fprintf(stderr, "failed to load texture: %s\n", path);
        return;
    }

    uint32_t current_width = (uint32_t)w;
    uint32_t current_height = (uint32_t)h;

    size_t current_size = current_width * current_height * 4;
    uint8_t* current_pixels = (uint8_t*)malloc(current_size);
    memcpy(current_pixels, pixels, current_size);
    stbi_image_free(pixels);

    for (uint32_t level = 0; level < 10; ++level)
    {
        UploadTextureLayer(tex_id, current_width, current_height, level, current_pixels);

        if (current_width == 1 && current_height == 1) break;

        uint32_t next_width = current_width > 1 ? (current_width / 2) : 1;
        uint32_t next_height = current_height > 1 ? (current_height / 2) : 1;

        size_t next_size = next_width * next_height * 4;
        uint8_t* next_pixels = (uint8_t*)malloc(next_size);

        for (uint32_t y = 0; y < next_height; ++y)
        {
            for (uint32_t x = 0; x < next_width; ++x)
            {
                uint32_t src_x = x * 2;
                uint32_t src_y = y * 2;

                unsigned int r = 0, g = 0, b = 0, a = 0;
                int count = 0;

                for (uint32_t dy = 0; dy < 2; ++dy)
                {
                    for (uint32_t dx = 0; dx < 2; ++dx)
                    {
                        uint32_t nx = src_x + dx;
                        uint32_t ny = src_y + dy;
                        if (nx < current_width && ny < current_height)
                        {
                            size_t idx = (ny * current_width + nx) * 4;
                            r += current_pixels[idx + 0];
                            g += current_pixels[idx + 1];
                            b += current_pixels[idx + 2];
                            a += current_pixels[idx + 3];
                            count++;
                        }
                    }
                }

                size_t dest_idx = (y * next_width + x) * 4;
                next_pixels[dest_idx + 0] = (uint8_t)(r / count);
                next_pixels[dest_idx + 1] = (uint8_t)(g / count);
                next_pixels[dest_idx + 2] = (uint8_t)(b / count);
                next_pixels[dest_idx + 3] = (uint8_t)(a / count);
            }
        }

        free(current_pixels);
        current_pixels = next_pixels;
        current_width = next_width;
        current_height = next_height;
    }

    free(current_pixels);
}
void LoadTextures()
{
    uint32_t offset = 0;
    LoadTexture("assets/alphamask.png", offset);
    offset++;
    LoadTexture("assets/grass.png", offset);
    offset++;
    LoadTexture("assets/dirt.png", offset);
    offset++;
    LoadTexture("assets/player.png", offset);
    offset++;
    LoadTexture("assets/player_red.png", offset);
    offset++;
    LoadTexture("assets/atlas_ui.png", offset);
    offset++;
    LoadTexture("assets/tree.png", offset);
    offset++;
    LoadTexture("assets/bush.png", offset);
    offset++;
    LoadTexture("assets/stone_wall.png", offset);
}

PipelineInfo CreatePipelineInfo(uint32_t opaque, uint32_t v_buffer_count, WGPUOptionalBool write, WGPUPrimitiveTopology topology,
                                WGPUCompareFunction compare, WGPUCullMode cull_mode)
{
    PipelineInfo result = {};

    WGPUBlendState blend_state = {};

    if (opaque)
    {
        blend_state.color.operation = WGPUBlendOperation_Add;
        blend_state.color.srcFactor = WGPUBlendFactor_One;
        blend_state.color.dstFactor = WGPUBlendFactor_Zero;
        blend_state.alpha.operation = WGPUBlendOperation_Add;
        blend_state.alpha.srcFactor = WGPUBlendFactor_One;
        blend_state.alpha.dstFactor = WGPUBlendFactor_Zero;
    }
    else
    {
        blend_state.color.operation = WGPUBlendOperation_Add;
        blend_state.color.srcFactor = WGPUBlendFactor_SrcAlpha;
        blend_state.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
        blend_state.alpha.operation = WGPUBlendOperation_Add;
        blend_state.alpha.srcFactor = WGPUBlendFactor_One;
        blend_state.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
    }

    if (v_buffer_count == 1)
    {
        result.vertex_attributes[0] = { .format = WGPUVertexFormat_Float32x3, .offset = offsetof(Vertex, pos),     .shaderLocation = 0 };
        result.vertex_attributes[1] = { .format = WGPUVertexFormat_Float32x2, .offset = offsetof(Vertex, uv),      .shaderLocation = 1 };
        result.vertex_attributes[2] = { .format = WGPUVertexFormat_Float32x4, .offset = offsetof(Vertex, weights), .shaderLocation = 2 };
        result.vertex_attributes[3] = { .format = WGPUVertexFormat_Uint32x4,  .offset = offsetof(Vertex, joints),  .shaderLocation = 3 };
        result.vertex_attributes[4] = { .format = WGPUVertexFormat_Float32x3, .offset = offsetof(Vertex, normals), .shaderLocation = 4 };

        result.vertex_buffer_layout.attributeCount = 5;
        result.vertex_buffer_layout.attributes = result.vertex_attributes;
        result.vertex_buffer_layout.arrayStride = sizeof(Vertex);
        result.vertex_buffer_layout.stepMode = WGPUVertexStepMode_Vertex;
        result.vertex_buffer_count = 1;
    }
    else
    {
        result.vertex_buffer_count = 0;
        result.vertex_buffer_layout = {};
    }

    result.blend_state = blend_state;
    result.depthCompare = compare;
    result.depthWriteEnabled = write;
    result.topology = topology;
    result.cullMode = cull_mode;

    return result;
}
WGPURenderPipeline CreatePipeline(const char* shaderSource, PipelineInfo pipeline_info)
{
    WGPUShaderSourceWGSL shaderCodeDesc = {};
    shaderCodeDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
    shaderCodeDesc.chain.next = nullptr;
    shaderCodeDesc.code = { shaderSource, WGPU_STRLEN };
    WGPUShaderModuleDescriptor shaderDesc = {};
    shaderDesc.nextInChain = &shaderCodeDesc.chain;

    WGPUShaderModule shaderModule = wgpuDeviceCreateShaderModule(vk.device, &shaderDesc);

    WGPUColorTargetState colorTarget = {};
    colorTarget.format = vk.surface_format;
    colorTarget.blend = &pipeline_info.blend_state;
    colorTarget.writeMask = WGPUColorWriteMask_All;

    WGPUFragmentState fragmentState = {};
    fragmentState.module = shaderModule;
    fragmentState.entryPoint = WGPUStringView{ "fs_main", WGPU_STRLEN };
    fragmentState.constantCount = 0;
    fragmentState.constants = nullptr;
    fragmentState.targetCount = 1;
    fragmentState.targets = &colorTarget;

    WGPUDepthStencilState depthStencilState = {};
    depthStencilState.format = WGPUTextureFormat_Depth32Float;
    depthStencilState.depthWriteEnabled = pipeline_info.depthWriteEnabled;
    depthStencilState.depthCompare = pipeline_info.depthCompare;

    WGPURenderPipelineDescriptor pipelineDesc = {};
    pipelineDesc.vertex.bufferCount = pipeline_info.vertex_buffer_count;
    pipelineDesc.vertex.buffers = &pipeline_info.vertex_buffer_layout;
    pipelineDesc.vertex.module = shaderModule;
    pipelineDesc.vertex.entryPoint = WGPUStringView{ "vs_main", WGPU_STRLEN };
    pipelineDesc.vertex.constantCount = 0;
    pipelineDesc.vertex.constants = nullptr;
    pipelineDesc.primitive.topology = pipeline_info.topology;
    pipelineDesc.primitive.stripIndexFormat = WGPUIndexFormat_Undefined;
    pipelineDesc.primitive.frontFace = WGPUFrontFace_CCW;
    pipelineDesc.primitive.cullMode = pipeline_info.cullMode;
    pipelineDesc.depthStencil = &depthStencilState;
    pipelineDesc.multisample.count = 1;
    pipelineDesc.multisample.mask = ~0u;
    pipelineDesc.multisample.alphaToCoverageEnabled = false;
    pipelineDesc.fragment = &fragmentState;
    pipelineDesc.layout = vk.global_pipeline_layout;

    WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(vk.device, &pipelineDesc);

    wgpuShaderModuleRelease(shaderModule);

    return pipeline;
}

WGPUBindGroupLayout CreateBindGroupsLayout()
{
    WGPUBindGroupLayoutEntry entries[8] = {};
    //gc.gubo
    entries[0].binding = 0;
    entries[0].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    entries[0].buffer.type = WGPUBufferBindingType_Uniform;
    entries[0].buffer.minBindingSize = sizeof(GUBO);
    //instances
    entries[1].binding = 1;
    entries[1].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    entries[1].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    entries[1].buffer.minBindingSize = sizeof(InstanceData) * MAX_INSTANCES;
    //texture array
    entries[2].binding = 2;
    entries[2].visibility = WGPUShaderStage_Fragment;
    entries[2].texture.sampleType = WGPUTextureSampleType_Float;
    entries[2].texture.viewDimension = WGPUTextureViewDimension_2DArray;
    entries[2].texture.multisampled = false;
    //sampler
    entries[3].binding = 3;
    entries[3].visibility = WGPUShaderStage_Fragment;
    entries[3].sampler.type = WGPUSamplerBindingType_Filtering;
    //map
    entries[4].binding = 4;
    entries[4].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    entries[4].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    entries[4].buffer.minBindingSize = sizeof(vk.map_data);
    //bones
    entries[5].binding = 5;
    entries[5].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    entries[5].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    entries[5].buffer.minBindingSize = sizeof(mat4) * MAX_BONES;
    //instances ui
    entries[6].binding = 6;
    entries[6].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    entries[6].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    entries[6].buffer.minBindingSize = sizeof(InstanceDataUI) * MAX_INSTANCES_UI;
    //instances bb
    entries[7].binding = 7;
    entries[7].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    entries[7].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    entries[7].buffer.minBindingSize = sizeof(InstanceDataWire) * MAX_INSTANCES_WIRE;

    WGPUBindGroupLayoutDescriptor layout_desc = {};
    layout_desc.entryCount = 8;
    layout_desc.entries = entries;
    WGPUBindGroupLayout layout = wgpuDeviceCreateBindGroupLayout(vk.device, &layout_desc);

    return layout;
}
WGPUBindGroup CreateBindGroups(WGPUBindGroupLayout layout)
{
    WGPUBindGroupEntry entries[8] = {};
    //gubo buffer
    entries[0].binding = 0;
    entries[0].buffer = vk.gubo_buffer.buffer;
    entries[0].size = sizeof(GUBO);
    entries[0].offset = 0;
    //instances buffer
    entries[1].binding = 1;
    entries[1].buffer = vk.instance_buffer.buffer;
    entries[1].size = WGPU_WHOLE_SIZE;
    entries[1].offset = 0;
    //texture array
    WGPUTextureViewDescriptor texture_array_view = {};
    texture_array_view.format = WGPUTextureFormat_RGBA8UnormSrgb;
    texture_array_view.dimension = WGPUTextureViewDimension_2DArray;
    texture_array_view.baseMipLevel = 0;
    texture_array_view.mipLevelCount = 10;
    texture_array_view.baseArrayLayer = 0;
    texture_array_view.arrayLayerCount = MAX_TEXTURES;
    texture_array_view.aspect = WGPUTextureAspect_All;
    vk.tex_array.view = wgpuTextureCreateView(vk.tex_array.tex, &texture_array_view);
    entries[2].binding = 2;
    entries[2].textureView = vk.tex_array.view;
    //sampler
    WGPUSamplerDescriptor sampler_desc = {};
    sampler_desc.addressModeU = WGPUAddressMode_Repeat;
    sampler_desc.addressModeV = WGPUAddressMode_Repeat;
    sampler_desc.addressModeW = WGPUAddressMode_Repeat;
    sampler_desc.magFilter = WGPUFilterMode_Linear;
    sampler_desc.minFilter = WGPUFilterMode_Linear;
    sampler_desc.mipmapFilter = WGPUMipmapFilterMode_Linear;
    sampler_desc.lodMinClamp = 0.0f;
    sampler_desc.lodMaxClamp = 32.0f;
    sampler_desc.maxAnisotropy = 16;
    vk.linear_sampler = wgpuDeviceCreateSampler(vk.device, &sampler_desc);
    entries[3].binding = 3;
    entries[3].sampler = vk.linear_sampler;
    //map buffer
    entries[4].binding = 4;
    entries[4].buffer = vk.map_buffer.buffer;
    entries[4].size = WGPU_WHOLE_SIZE;
    entries[4].offset = 0;
    //bones buffer
    entries[5].binding = 5;
    entries[5].buffer = vk.bones_buffer.buffer;
    entries[5].size = WGPU_WHOLE_SIZE;
    entries[5].offset = 0;
    //instances ui buffer
    entries[6].binding = 6;
    entries[6].buffer = vk.instance_ui_buffer.buffer;
    entries[6].size = WGPU_WHOLE_SIZE;
    entries[6].offset = 0;
    //instances buffer
    entries[7].binding = 7;
    entries[7].buffer = vk.instance_wire_buffer.buffer;
    entries[7].size = WGPU_WHOLE_SIZE;
    entries[7].offset = 0;

    WGPUBindGroupDescriptor group_desc = {};
    group_desc.layout = layout;
    group_desc.entryCount = 8;
    group_desc.entries = entries;

    WGPUBindGroup bind_groups = wgpuDeviceCreateBindGroup(vk.device, &group_desc);

    return bind_groups;
}

WGPUBuffer CreateBuffer(WGPUBufferUsage flags, uint64_t size)
{
    WGPUBufferDescriptor desc = {};
    desc.nextInChain = nullptr;
    desc.label = WGPUStringView{ "GPU buffer.", WGPU_STRLEN };
    desc.usage = flags;
    desc.size = size;
    desc.mappedAtCreation = false;
    WGPUBuffer buffer = wgpuDeviceCreateBuffer(vk.device, &desc);

    return buffer;
}
WGPUBuffer CreateMappedBuffer(WGPUBufferUsage flags, uint64_t size, const void* initialData)
{
    WGPUBufferDescriptor desc = {};
    desc.nextInChain = nullptr;
    desc.label = WGPUStringView{ "GPU buffer.", WGPU_STRLEN };
    desc.usage = flags;
    desc.size = size;
    desc.mappedAtCreation = true;
    WGPUBuffer buffer = wgpuDeviceCreateBuffer(vk.device, &desc);

    void* mapped = wgpuBufferGetMappedRange(buffer, 0, size);
    memcpy(mapped, initialData, size);
    wgpuBufferUnmap(buffer);

    return buffer;
}
void CopyBuffer(WGPUBuffer source, WGPUBuffer dest, uint32_t size)
{
    WGPUCommandEncoder encoder = BeginCMDbuffer();

    wgpuCommandEncoderCopyBufferToBuffer(encoder, source, 0, dest, 0, size);

    WGPUCommandBuffer command = EndCMDBuffer(encoder);
    SubmitCMD(command);
}
void InitializeBuffers()
{
    //vertex 
    vk.vertex_buffer.size = sizeof(Vertex) * vk.vertex_data.size();
    vk.vertex_buffer.buffer = CreateBuffer(WGPUBufferUsage_CopyDst | WGPUBufferUsage_Vertex, vk.vertex_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.vertex_buffer.buffer, 0, vk.vertex_data.data(), vk.vertex_buffer.size);

    //index 
    vk.index_buffer.size = sizeof(uint32_t) * vk.index_data.size();
    vk.index_buffer.buffer = CreateBuffer(WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst, vk.index_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.index_buffer.buffer, 0, vk.index_data.data(), vk.index_buffer.size);

    //gubo 
    vk.gubo_buffer.size = sizeof(GUBO);
    vk.gubo_buffer.buffer = CreateBuffer(WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst, vk.gubo_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.gubo_buffer.buffer, 0, &gc.gubo, vk.gubo_buffer.size);

    //instance 
    vk.instance_buffer.size = sizeof(InstanceData) * MAX_INSTANCES;
    vk.instance_buffer.buffer = CreateBuffer(WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst, vk.instance_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, 0, vk.instance_data, vk.instance_buffer.size);

    //indirect 
    vk.indirect_buffer.size = sizeof(DrawIndexedIndirectCommand) * MAX_INDIRECT_CMDS;
    vk.indirect_buffer.buffer = CreateBuffer(WGPUBufferUsage_Indirect | WGPUBufferUsage_CopyDst, vk.indirect_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, vk.indirect_buffer.size);

    //map 
    vk.map_buffer.size = sizeof(vk.map_data);
    vk.map_buffer.buffer = CreateBuffer(WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst, vk.map_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.map_buffer.buffer, 0, vk.map_data, vk.map_buffer.size);

    //bones 
    vk.bones_buffer.size = sizeof(mat4) * MAX_BONES;
    vk.bones_buffer.buffer = CreateBuffer(WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst, vk.bones_buffer.size);

    //instance ui
    vk.instance_ui_buffer.size = sizeof(InstanceDataUI) * MAX_INSTANCES_UI;
    vk.instance_ui_buffer.buffer = CreateBuffer(WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst, vk.instance_ui_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.instance_ui_buffer.buffer, 0, vk.instance_data_ui, vk.instance_ui_buffer.size);

    //instance bb
    vk.instance_wire_buffer.size = sizeof(InstanceDataWire) * MAX_INSTANCES_WIRE;
    vk.instance_wire_buffer.buffer = CreateBuffer(WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst, vk.instance_wire_buffer.size);
    wgpuQueueWriteBuffer(vk.queue, vk.instance_wire_buffer.buffer, 0, vk.instance_data_wire, vk.instance_wire_buffer.size);
}

void RecordIndirectCmds(ModelMeshes model)
{
    for (uint32_t i = 0; i < model.submesh_count; ++i)
    {
        uint32_t index = model.submesh_index + i;

        DrawIndexedIndirectCommand cmd{};
        cmd.index_count = vk.meshes_alloc[index].index_count;
        cmd.instance_count = model.active_instances;
        cmd.first_index = vk.meshes_alloc[index].first_index;
        cmd.vertex_offset = vk.meshes_alloc[index].vertex_offset;
        cmd.first_instance = model.base_instance;

        vk.indirect_cmds[vk.active_commands++] = cmd;
    }
}
ufbx_matrix EvalNodeWorldMatrix(ufbx_anim* anim, ufbx_node* node, double time)
{
    ufbx_transform local_xform = ufbx_evaluate_transform(anim, node, time);
    ufbx_matrix world_mat = ufbx_transform_to_matrix(&local_xform);

    for (const ufbx_node* parent = node->parent; parent != nullptr; parent = parent->parent)
    {
        ufbx_transform parent_xform = ufbx_evaluate_transform(anim, parent, time);
        ufbx_matrix parent_mat = ufbx_transform_to_matrix(&parent_xform);
        world_mat = ufbx_matrix_mul(&parent_mat, &world_mat);
    }

    return world_mat;
}
void BakeModelAnimations(ModelMeshes* model_mesh)
{
    if (!model_mesh->mesh || model_mesh->mesh->skin_deformers.count == 0) return;
    ufbx_skin_deformer* skin = model_mesh->mesh->skin_deformers.data[0];

    for (int i = 0; i < ArrayCount(model_mesh->animation); ++i)
    {
        ufbx_anim* anim = model_mesh->animation[i];
        if (!anim) continue;

        double duration = anim->time_end - anim->time_begin;
        double sample_rate = 60.0;
        int total_frames = (int)std::round(duration * sample_rate);

        BakedAnimation& baked = model_mesh->baked_animations[i];
        baked.duration = (double)total_frames / sample_rate;
        baked.frames.resize(total_frames);

        for (int f = 0; f < total_frames; ++f)
        {
            double time = anim->time_begin + (double)f / sample_rate;
            if (time > anim->time_end) time = anim->time_end;

            //ufbx_evaluate_opts opts = { 0 };
            //ufbx_scene* eval = ufbx_evaluate_scene(model_mesh->anim_scene, anim, time, &opts, NULL);

            baked.frames[f].bone_matrices.resize(skin->clusters.count);

            for (size_t b = 0; b < skin->clusters.count; ++b)
            {
                ufbx_skin_cluster* cluster = skin->clusters.data[b];
                ufbx_node* bone_node = cluster->bone_node;
                ufbx_node* anim_node = bone_node ? ufbx_find_node(model_mesh->anim_scene, bone_node->name.data) : nullptr;
                ufbx_node* target_node = anim_node ? anim_node : bone_node;

                ufbx_matrix bone_world = EvalNodeWorldMatrix(anim, target_node, time);
                ufbx_matrix skin_mat = ufbx_matrix_mul(&bone_world, &cluster->geometry_to_bone);

                mat4 bones = {};
                bones.column[0] = { (float)skin_mat.cols[0].x, (float)skin_mat.cols[0].y, (float)skin_mat.cols[0].z, 0.0f };
                bones.column[1] = { (float)skin_mat.cols[1].x, (float)skin_mat.cols[1].y, (float)skin_mat.cols[1].z, 0.0f };
                bones.column[2] = { (float)skin_mat.cols[2].x, (float)skin_mat.cols[2].y, (float)skin_mat.cols[2].z, 0.0f };
                bones.column[3] = { (float)skin_mat.cols[3].x, (float)skin_mat.cols[3].y, (float)skin_mat.cols[3].z, 1.0f };

                baked.frames[f].bone_matrices[b] = bones;
            }
            //ufbx_free_scene(eval);
        }
    }
}
ModelMeshes LoadModel(const char* path)
{
    ModelMeshes my_model = {};

    ufbx_load_opts opts =
    {
        .target_axes = ufbx_axes_right_handed_z_up,
        .target_unit_meters = 1.0f,
    };

    ufbx_error error;
    ufbx_scene* scene = ufbx_load_file(path, &opts, &error);
    if (!scene)
    {
        fprintf(stderr, "failed to load scene: %s\n", error.description.data);
        return my_model;
    }

    my_model.submesh_index = static_cast<uint32_t>(vk.meshes_alloc.size());

    for (uint32_t n = 0; n < scene->nodes.count; n++)
    {
        ufbx_node* node = scene->nodes.data[n];
        if (!node->mesh) continue;

        if (node->mesh->skin_deformers.count > 0)
        {
            my_model.mesh = node->mesh;
        }

        printf("submesh %d: %s ", my_model.submesh_index, node->name.data);
        ufbx_mesh* mesh = node->mesh;

        ufbx_skin_deformer* skin = (node->mesh->skin_deformers.count > 0) ? node->mesh->skin_deformers.data[0] : nullptr;
        for (uint32_t s = 0; s < mesh->material_parts.count; s++)
        {
            ufbx_mesh_part submesh = mesh->material_parts.data[s];

            Submesh my_submesh;
            my_submesh.first_index = vk.index_data.size();
            my_submesh.vertex_offset = vk.vertex_data.size();

            size_t num_tri_indices = mesh->max_face_triangles * 3;
            uint32_t* tri_indices = (uint32_t*)calloc(num_tri_indices, sizeof(uint32_t));

            for (uint32_t f = 0; f < submesh.num_faces; f++)
            {
                ufbx_face face = mesh->faces.data[submesh.face_indices.data[f]];

                uint32_t num_tris = ufbx_triangulate_face(tri_indices, num_tri_indices, mesh, face);

                for (uint32_t i = 0; i < num_tris * 3; i++)
                {
                    uint32_t index = tri_indices[i];
                    Vertex my_vertex = {};

                    for (uint32_t w = 0; w < 4; w++)
                    {
                        my_vertex.weights[w] = 0.0f;
                        my_vertex.joints[w] = 0;
                    }

                    if (skin)
                    {
                        uint32_t cp_index = mesh->vertex_indices.data[index];

                        if (cp_index < skin->vertices.count)
                        {
                            ufbx_skin_vertex skin_vert = skin->vertices.data[cp_index];
                            size_t num_weights = skin_vert.num_weights;
                            if (num_weights > 4) num_weights = 4;

                            float total_weight = 0.0f;
                            for (uint32_t nw = 0; nw < num_weights; nw++)
                            {
                                ufbx_skin_weight skin_weight = skin->weights.data[skin_vert.weight_begin +nw];
                                my_vertex.joints[nw] = skin_weight.cluster_index;
                                my_vertex.weights[nw] = (float)skin_weight.weight;
                                total_weight += (float)skin_weight.weight;
                            }

                            if (total_weight > 0.0f)
                            {
                                for (uint32_t w = 0; w < 4; w++)
                                {
                                    my_vertex.weights[w] /= total_weight;
                                }
                            }
                        }
                    }
                    ufbx_vec3 pos = ufbx_get_vertex_vec3(&mesh->vertex_position, index);
                    ufbx_vec2 uv = ufbx_get_vertex_vec2(&mesh->vertex_uv, index);
                    ufbx_vec3 normal = ufbx_get_vertex_vec3(&mesh->vertex_normal, index);

                    my_vertex.pos.x = (float)pos.x;
                    my_vertex.pos.y = (float)pos.y;
                    my_vertex.pos.z = (float)pos.z;
                    my_vertex.uv.x = (float)uv.x;
                    my_vertex.uv.y = 1.0f - (float)uv.y;
                    my_vertex.normals.x = (float)normal.x;
                    my_vertex.normals.y = (float)normal.y;
                    my_vertex.normals.z = (float)normal.z;

                    vk.vertex_data.push_back(my_vertex);
                    uint32_t relative_index = static_cast<uint32_t>(vk.vertex_data.size() - 1 - my_submesh.vertex_offset);
                    vk.index_data.push_back(relative_index);
                }
            }
            free(tri_indices);
            my_submesh.index_count = static_cast<uint32_t>(vk.index_data.size() - my_submesh.first_index);
            vk.meshes_alloc.push_back(my_submesh);
        }
        printf("\n");
    }
    my_model.submesh_count = static_cast<uint32_t>(vk.meshes_alloc.size()) - my_model.submesh_index;

    return my_model;
}
void LoadAnimations(ModelMeshes* model, const char* anim_path)
{
    ufbx_load_opts opts =
    {
        .target_axes = ufbx_axes_right_handed_z_up,
        .target_unit_meters = 1.0f,
    };

    ufbx_error error;
    model->anim_scene = ufbx_load_file(anim_path, &opts, &error);
    if (!model->anim_scene)
    {
        fprintf(stderr, "failed to load scene: %s\n", error.description.data);
    }

    if (model->anim_scene->anim_stacks.count > 0)
    {
        model->animation[0] = model->anim_scene->anim_stacks.data[0]->anim;  //tpose
        model->animation[1] = model->anim_scene->anim_stacks.data[9]->anim;  //idle
        model->animation[2] = model->anim_scene->anim_stacks.data[28]->anim; //roll
        model->animation[3] = model->anim_scene->anim_stacks.data[24]->anim; //punch
        model->animation[4] = model->anim_scene->anim_stacks.data[38]->anim; //run
        model->animation[5] = model->anim_scene->anim_stacks.data[36]->anim; //spell
        model->animation[6] = model->anim_scene->anim_stacks.data[44]->anim; //slow walk 
        model->animation[7] = model->anim_scene->anim_stacks.data[4]->anim;  //death
        model->animation[8] = model->anim_scene->anim_stacks.data[24]->anim;
        model->animation[9] = model->anim_scene->anim_stacks.data[36]->anim; 
        model->animation[10] = model->anim_scene->anim_stacks.data[34]->anim; 
        model->animation[11] = model->anim_scene->anim_stacks.data[41]->anim; 

        for (uint32_t i = 0; i < model->anim_scene->anim_stacks.count; i++)
        {
            ufbx_string name = model->anim_scene->anim_stacks.data[i]->name;
            printf("%s %d\n", name.data, i);
        }
    }
}
void LoadAnimationsWolf(ModelMeshes* model, const char* anim_path)
{
    ufbx_load_opts opts =
    {
        .target_axes = ufbx_axes_right_handed_z_up,
        .target_unit_meters = 1.0f,
    };

    ufbx_error error;
    model->anim_scene = ufbx_load_file(anim_path, &opts, &error);
    if (!model->anim_scene)
    {
        fprintf(stderr, "failed to load scene: %s\n", error.description.data);
    }

    if (model->anim_scene->anim_stacks.count > 0)
    {
        model->animation[0] = model->anim_scene->anim_stacks.data[0]->anim;
        model->animation[1] = model->anim_scene->anim_stacks.data[1]->anim;
        model->animation[2] = model->anim_scene->anim_stacks.data[2]->anim;
        model->animation[3] = model->anim_scene->anim_stacks.data[3]->anim;
        model->animation[4] = model->anim_scene->anim_stacks.data[4]->anim;
        model->animation[5] = model->anim_scene->anim_stacks.data[5]->anim;
        model->animation[6] = model->anim_scene->anim_stacks.data[6]->anim;
        model->animation[7] = model->anim_scene->anim_stacks.data[7]->anim;
        model->animation[8] = model->anim_scene->anim_stacks.data[8]->anim;
        model->animation[9] = model->anim_scene->anim_stacks.data[9]->anim;
        model->animation[10] = model->anim_scene->anim_stacks.data[10]->anim;
        model->animation[11] = model->anim_scene->anim_stacks.data[11]->anim;

        for (uint32_t i = 0; i < model->anim_scene->anim_stacks.count; i++)
        {
            ufbx_string name = model->anim_scene->anim_stacks.data[i]->name;
            printf("%s %d\n", name.data, i);
        }
    }
}
void InitModel(const char* path, uint32_t max_instances, uint32_t offset)
{
    ModelMeshes model = LoadModel(path);
    model.base_instance = offset;
    model.active_instances = 1;
    model.max_instances = max_instances;

    RecordIndirectCmds(model);

    vk.total_submesh_count += model.submesh_count;
    vk.model_meshes.push_back(model);
}
void InitModels()
{
    uint32_t offset = 0;
    InitModel("assets/plane.fbx", 1, offset);
    offset += vk.model_meshes[0].max_instances;
    InitModel("assets/test_model.fbx", 2, offset);
    offset += vk.model_meshes[1].max_instances;
    InitModel("assets/tree.fbx", 100, offset);
    offset += vk.model_meshes[2].max_instances;
    InitModel("assets/bush.fbx", 25, offset);
    offset += vk.model_meshes[3].max_instances;
    InitModel("assets/stone_wall.fbx", 25, offset);

    LoadAnimations(&vk.model_meshes[1], "assets/test_anim.fbx");
    BakeModelAnimations(&vk.model_meshes[1]);

    //LoadAnimationsWolf(&vk.model_meshes[2], "assets/Wolf.fbx");
    //BakeModelAnimations(&vk.model_meshes[2]);
}

void SetKey(uint8_t Key)
{
    if (gc.input.current_key == Key)
    {
        gc.input.current_key = 0;
    }
    else
    {
        gc.input.current_key = Key;
    }
}
void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (action == GLFW_PRESS)
    {
        if (key == GLFW_KEY_E || key == GLFW_KEY_Q)
        {
            if (mods & GLFW_MOD_SHIFT)
            {
                SetKey(key);
            }
        }
        else if (key == GLFW_KEY_A)
        {
            SetKey(key);
        }
    }

    switch (key)
    {
        case GLFW_KEY_0:
        {
            if (action == GLFW_PRESS)
            {
                //print_statics();
            }
        } break;
        case GLFW_KEY_1:
        {
            if (action == GLFW_PRESS)
            {
                //add_tree();
            }
        } break;
        case GLFW_KEY_2:
        {
            if (action == GLFW_PRESS)
            {
                //add_bush();
            }
        } break;
        case GLFW_KEY_3:
        {
            if (action == GLFW_PRESS)
            {
                //add_stone_wall();
            }
        } break;
        case GLFW_KEY_Q:
        {
            if (action == GLFW_PRESS && !(mods & GLFW_MOD_SHIFT))
            {
                if (gc.player_local[web.host_id].q_spell.cd > 0.0f) break;
                if (gc.player_local[web.host_id].q_casting) break;

                gc.input.collision = GetRayCollisionBox(gc.input.ray, gc.world_box);
                if (!gc.input.collision.hit) break;

                float dx = gc.input.collision.point.x - gc.player_local[web.host_id].pos.x;
                float dy = gc.input.collision.point.y - gc.player_local[web.host_id].pos.y;

                gc.player_local[web.host_id].mov.x = dx;
                gc.player_local[web.host_id].mov.y = dy;
                gc.player_local[web.host_id].mov = v3_normalize(gc.player_local[web.host_id].mov);
                gc.player_local[web.host_id].angle = (atan2f(dy, dx));

                gc.player_server[web.host_id].status_flags &= ~IS_HEALING;
                gc.player_local[web.host_id].rolling = false;
                gc.player_local[web.host_id].moving = false;
                gc.player_local[web.host_id].a_clicking = false;
                gc.player_local[web.host_id].e_casting = false;
                gc.player_local[web.host_id].q_casting = true;

                gc.player_local[web.host_id].q_spell.pos.x = gc.input.collision.point.x;
                gc.player_local[web.host_id].q_spell.pos.y = gc.input.collision.point.y;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(gc.input.collision.point.x, gc.input.collision.point.y, KEY_Q, PRESSED, 2);
                #endif
            }
        } break;
        case GLFW_KEY_W:
        {
        } break;
        case GLFW_KEY_E:
        {
            if (action == GLFW_PRESS && !(mods & GLFW_MOD_SHIFT))
            {
                if (gc.player_local[web.host_id].e_spell.cd > 0.0f) break;
                if (gc.player_local[web.host_id].e_casting) break;

                gc.input.collision = GetRayCollisionBox(gc.input.ray, gc.world_box);
                if (!gc.input.collision.hit) break;

                float dx = gc.input.collision.point.x - gc.player_local[web.host_id].pos.x;
                float dy = gc.input.collision.point.y - gc.player_local[web.host_id].pos.y;

                gc.player_local[web.host_id].mov.x = dx;
                gc.player_local[web.host_id].mov.y = dy;
                gc.player_local[web.host_id].mov = v3_normalize(gc.player_local[web.host_id].mov);
                gc.player_local[web.host_id].angle = (atan2f(dy, dx));

                gc.player_server[web.host_id].status_flags &= ~IS_HEALING;
                gc.player_local[web.host_id].rolling = false;
                gc.player_local[web.host_id].moving = false;
                gc.player_local[web.host_id].a_clicking = false;
                gc.player_local[web.host_id].e_casting = true;

                gc.player_local[web.host_id].e_spell.pos.x = gc.input.collision.point.x;
                gc.player_local[web.host_id].e_spell.pos.y = gc.input.collision.point.y;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(gc.input.collision.point.x, gc.input.collision.point.y, KEY_E, PRESSED, 2);
                #endif
            }
        } break;
        case GLFW_KEY_R:
        {
            if (gc.player_local[web.host_id].inst_heal_cd > 0.0f) break;
            gc.player_local[web.host_id].inst_heal_cd = 15.0f;

            #ifdef __EMSCRIPTEN__
            JS_SendInput(0.0f, 0.0f, KEY_R, PRESSED, 2);
            JS_PlaySound("rejuv", 1.0f);
            #endif
        } break;
        case GLFW_KEY_D:
        {
            if (action == GLFW_PRESS)
            {
                if (gc.player_local[web.host_id].heal_cd > 0.0f) break;
                if (gc.player_local[web.host_id].rolling) break;

                gc.player_local[web.host_id].heal_cd = 15.0f;

                gc.player_server[web.host_id].status_flags |= IS_D_CLICKING;
                gc.player_local[web.host_id].a_clicking = false;
                gc.player_local[web.host_id].e_casting = false;
                #ifdef __EMSCRIPTEN__
                JS_SendInput(0.0f, 0.0f, KEY_D, PRESSED, 2);
                #endif
            }
            if (action == GLFW_RELEASE)
            {
                gc.player_server[web.host_id].status_flags &= ~IS_D_CLICKING;
                #ifdef __EMSCRIPTEN__
                JS_SendInput(0.0f, 0.0f, KEY_D, RELEASED, 2);
                 #endif
            }
        } break;
        case GLFW_KEY_F:
        {
            if (action == GLFW_PRESS)
            {
                if (gc.player_server[web.host_id].status_flags & IS_ROOTED) break;

                gc.input.collision = GetRayCollisionBox(gc.input.ray, gc.world_box);
                if (!gc.input.collision.hit) break;
                if (gc.player_local[web.host_id].roll_cd != 0.0f) break;
                vk.dest_circle = false;
                vk.dest_timer = 0.0f;

                float dx = gc.input.collision.point.x - gc.player_local[web.host_id].pos.x;
                float dy = gc.input.collision.point.y - gc.player_local[web.host_id].pos.y;
                float dist_sq = (dx * dx) + (dy * dy);
                if (dist_sq < 0.0001f) break;

                gc.player_local[web.host_id].roll_cd = 4.0f;
                float dist = sqrtf(dist_sq);
                float target_dist = 5.0f;

                float dir_x = dx / dist;
                float dir_y = dy / dist;

                gc.player_local[web.host_id].dest.x = gc.player_local[web.host_id].pos.x + (dir_x * target_dist);
                gc.player_local[web.host_id].dest.y = gc.player_local[web.host_id].pos.y + (dir_y * target_dist);

                dx = gc.player_local[web.host_id].dest.x - gc.player_local[web.host_id].pos.x;
                dy = gc.player_local[web.host_id].dest.y - gc.player_local[web.host_id].pos.y;

                gc.player_local[web.host_id].mov.x = dx;
                gc.player_local[web.host_id].mov.y = dy;
                gc.player_local[web.host_id].mov = v3_normalize(gc.player_local[web.host_id].mov);
                gc.player_local[web.host_id].angle = (atan2f(dy, dx));

                uint32_t active_frames = 14.0f;
                uint32_t recovery_frames = 2.0f;
                uint32_t total_anim_frames = active_frames + recovery_frames;
                gc.player_local[web.host_id].roll_frames = total_anim_frames;

                gc.player_local[web.host_id].roll_speed = target_dist / active_frames;

                gc.player_local[web.host_id].moving = false;
                gc.player_local[web.host_id].a_clicking = false;
                gc.player_local[web.host_id].e_casting = false;
                gc.player_local[web.host_id].rolling = true;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(gc.input.collision.point.x, gc.input.collision.point.y, KEY_F, PRESSED, 2);
                #endif
            }
        } break;
        case GLFW_KEY_S:
        {
            if (action == GLFW_PRESS)
            {
                if (gc.player_local[web.host_id].rolling) break;

                gc.player_local[web.host_id].moving = false;
                #ifdef __EMSCRIPTEN__
                JS_SendInput(0.0f, 0.0f, KEY_S, PRESSED, 2);
                #endif
            }
        } break;
        case GLFW_KEY_B:
        {
            if (action == GLFW_PRESS)
            {
                if (gc.gubo.debug)
                {
                    gc.gubo.debug = 0;
                }
                else { gc.gubo.debug = 1; }
            }
        } break;
        case GLFW_KEY_SPACE:
        {
            if (action == GLFW_PRESS)
            {
                gc.input.spacebar.ended_down = true;
            }
            else if (action == GLFW_RELEASE)
            {
                gc.input.spacebar.ended_down = false;
            }
        } break;
        case GLFW_KEY_A:
        {
        } break;
        default:
        {
        } break;
    }
}
void CursorPosCallback(GLFWwindow* window, double x, double y)
{
    gc.input.mouse_pos.x = clamp((float)x, 0.0f, win.extent_x - 20.0f);
    gc.input.mouse_pos.y = clamp((float)y, 0.0f, win.extent_y - 20.0f);
}
void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    if (action == GLFW_PRESS)
    {
        SetKey(button);
    }

    switch (button)
    {
        case GLFW_MOUSE_BUTTON_RIGHT:
        {
            if (action == GLFW_PRESS)
            {
                if (gc.player_server[web.host_id].status_flags & IS_ROOTED) break;

                gc.input.collision = GetRayCollisionBox(gc.input.ray, gc.world_box);
                if (!gc.input.collision.hit) break;
                vk.dest_circle = true;
                vk.dest_timer = 0.0f;
                if (gc.player_local[web.host_id].rolling)
                {
                    gc.player_local[web.host_id].queued_dest = gc.input.collision.point;
                    gc.player_local[web.host_id].queued_move = true;

                    #ifdef __EMSCRIPTEN__
                    JS_SendInput(gc.input.collision.point.x, gc.input.collision.point.y, MBR, PRESSED, 2);
                    #endif
                    return;
                }

                //local movement
                gc.player_local[web.host_id].dest.x = gc.input.collision.point.x;
                gc.player_local[web.host_id].dest.y = gc.input.collision.point.y;
                gc.player_local[web.host_id].mov.x  = gc.player_local[web.host_id].dest.x - gc.player_local[web.host_id].pos.x;
                gc.player_local[web.host_id].mov.y  = gc.player_local[web.host_id].dest.y - gc.player_local[web.host_id].pos.y;
                gc.player_local[web.host_id].mov    = v3_normalize(gc.player_local[web.host_id].mov);
                gc.player_local[web.host_id].angle  = (atan2f(gc.player_local[web.host_id].mov.y, gc.player_local[web.host_id].mov.x));

                gc.player_local[web.host_id].rolling = false;
                gc.player_local[web.host_id].a_clicking = false;
                gc.player_local[web.host_id].e_casting = false;
                gc.player_local[web.host_id].q_casting = false;
                gc.player_local[web.host_id].moving = true;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(gc.input.collision.point.x, gc.input.collision.point.y, MBR, PRESSED, 2);
                #endif
            }
        } break;
        case GLFW_MOUSE_BUTTON_LEFT:
        {
            if (action == GLFW_PRESS)
            {
                gc.input.collision = GetRayCollisionAttackPlane(gc.input.ray);
                if (!gc.input.collision.hit) break;

                gc.player_local[web.host_id].dest = gc.input.collision.point;
                gc.player_local[web.host_id].mov.x = gc.player_local[web.host_id].dest.x - gc.player_local[web.host_id].pos.x;
                gc.player_local[web.host_id].mov.y = gc.player_local[web.host_id].dest.y - gc.player_local[web.host_id].pos.y;
                gc.player_local[web.host_id].mov = v3_normalize(gc.player_local[web.host_id].mov);
                gc.player_local[web.host_id].angle = (atan2f(gc.player_local[web.host_id].mov.y, gc.player_local[web.host_id].mov.x));

                gc.player_local[web.host_id].moving = false;
                gc.player_local[web.host_id].rolling = false;
                gc.player_local[web.host_id].q_casting = false;
                gc.player_local[web.host_id].e_casting = false;
                gc.player_local[web.host_id].a_clicking = true;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(gc.player_local[web.host_id].dest.x, gc.player_local[web.host_id].dest.y, MBL, PRESSED, 2);
                #endif
            }
        } break;
        default:
        {
        } break;
    }
}
void FocusCallback(GLFWwindow* window, int focused)
{
}

WGPUTextureView AcquireNextFrameView(WGPUSurfaceTexture* surface_tex)
{
    wgpuSurfaceGetCurrentTexture(vk.surface, surface_tex);

    if (surface_tex->status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        surface_tex->status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)
    {
        std::cerr << "failed to acquire surface texture. status: "
            << static_cast<int>(surface_tex->status)
            << std::endl;
        wgpuTextureRelease(surface_tex->texture);
        return nullptr;
    }

    WGPUTextureViewDescriptor view_desc = {};
    view_desc.format = vk.surface_format;
    view_desc.dimension = WGPUTextureViewDimension_2D;
    view_desc.baseMipLevel = 0;
    view_desc.mipLevelCount = 1;
    view_desc.baseArrayLayer = 0;
    view_desc.arrayLayerCount = 1;
    view_desc.aspect = WGPUTextureAspect_All;

    WGPUTextureView view = wgpuTextureCreateView(surface_tex->texture, &view_desc);

    return view;
}

void InitVk()
{
#ifdef __EMSCRIPTEN__
    int init_width = EM_ASM_INT({
        return Math.round(window.innerWidth * (window.devicePixelRatio || 1));
        });

    int init_height = EM_ASM_INT({
        return Math.round(window.innerHeight * (window.devicePixelRatio || 1));
        });
#endif
    //window 
    if (!glfwInit())
    {
        std::cerr << "could not initialize GLFW." << std::endl;
        return;
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);

#ifdef __EMSCRIPTEN__
    win.handle = glfwCreateWindow(init_width, init_height, "Earthworm Applications", nullptr, nullptr);
#else
    win.handle = glfwCreateWindow(1920, 1080, "Earthworm Applications", nullptr, nullptr);
#endif
    if (win.handle == nullptr)
    {
        std::cerr << "could not open window." << std::endl;
        return;
    }
    glfwGetFramebufferSize(win.handle, &win.extent_x, &win.extent_y);
    glfwGetWindowSize(win.handle, &win.x, &win.y);

    glfwSetKeyCallback(win.handle, KeyCallback);
    glfwSetMouseButtonCallback(win.handle, MouseButtonCallback);
    glfwSetCursorPosCallback(win.handle, CursorPosCallback);
    glfwSetWindowFocusCallback(win.handle, FocusCallback);

    if (glfwRawMouseMotionSupported())
    {
        glfwSetInputMode(win.handle, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }

    //instance
    vk.instance = wgpuCreateInstance(nullptr);
    if (vk.instance == nullptr)
    {
        std::cerr << "could not create instance." << std::endl;
    }
    std::cout << "instance: " << vk.instance << std::endl;

    //surface
#ifdef __EMSCRIPTEN__
    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvas_desc = {};
    canvas_desc.chain.sType = WGPUSType_EmscriptenSurfaceSourceCanvasHTMLSelector;
    canvas_desc.selector = WGPUStringView{ "#canvas", WGPU_STRLEN };
    WGPUSurfaceDescriptor surface_desc = {};
    surface_desc.nextInChain = &canvas_desc.chain;
    vk.surface = wgpuInstanceCreateSurface(vk.instance, &surface_desc);
#else
    WGPUSurfaceSourceWindowsHWND hwnd_desc = {};
    hwnd_desc.chain.sType = WGPUSType_SurfaceSourceWindowsHWND;
    hwnd_desc.hinstance = GetModuleHandle(NULL);
    hwnd_desc.hwnd = glfwGetWin32Window(win.handle);

    WGPUSurfaceDescriptor surface_desc = {};
    surface_desc.nextInChain = (WGPUChainedStruct*)&hwnd_desc; //maybe const WGPUChainedStruct* for web Idk
    vk.surface = wgpuInstanceCreateSurface(vk.instance, &surface_desc);
#endif

    if (vk.surface == nullptr)
    {
        std::cerr << "could not create surface." << std::endl;
        return;
    }
    std::cout << "surface: " << vk.surface << std::endl;

    //adapter
    WGPURequestAdapterOptions adapter_options = {};
    adapter_options.powerPreference = WGPUPowerPreference_HighPerformance;
    adapter_options.forceFallbackAdapter = false;
    adapter_options.compatibleSurface = vk.surface;

    WGPURequestAdapterCallbackInfo adapter_callback_info = {};
    adapter_callback_info.mode = WGPUCallbackMode_AllowSpontaneous;
    adapter_callback_info.callback = AdapterCallback;
    adapter_callback_info.userdata1 = nullptr;

    wgpuInstanceRequestAdapter(vk.instance, &adapter_options, adapter_callback_info);
#ifdef __EMSCRIPTEN__
    while (!vk.adapter_request)
    {
        emscripten_sleep(10);
    }
#endif  
    if (vk.adapter == nullptr)
    {
        std::cerr << "could not request adapter." << std::endl;

        return;
    }
    std::cout << "adapter: ";

    WGPULimits adapter_limits = {};
    if (wgpuAdapterGetLimits(vk.adapter, &adapter_limits) == WGPUStatus_Success)
    {
        std::cout << adapter_limits.maxTextureDimension2D << " ";
        std::cout << adapter_limits.maxTextureDimension3D << " ";
        std::cout << adapter_limits.maxVertexBuffers << " ";
        std::cout << adapter_limits.maxTextureArrayLayers << " ";
        std::cout << adapter_limits.maxBindGroups << " ";
        std::cout << adapter_limits.maxBindingsPerBindGroup << " ";
        std::cout << adapter_limits.maxBufferSize << " ";
        std::cout << adapter_limits.maxVertexAttributes << std::endl;
    }

    //device
    WGPUFeatureName required_feature = WGPUFeatureName_IndirectFirstInstance;
    WGPUDeviceDescriptor device_descriptor = {};
    device_descriptor.requiredLimits = &adapter_limits;
    device_descriptor.uncapturedErrorCallbackInfo.callback = ErrorCallback;
    device_descriptor.requiredFeatures = &required_feature;
    device_descriptor.requiredFeatureCount = 1;

    WGPURequestDeviceCallbackInfo device_callback_info = {};
    device_callback_info.mode = WGPUCallbackMode_AllowSpontaneous;
    device_callback_info.callback = DeviceCallback;

    wgpuAdapterRequestDevice(vk.adapter, &device_descriptor, device_callback_info);
#ifdef __EMSCRIPTEN__   
    while (!vk.device_request)
    {
        emscripten_sleep(10);
    }
#endif
    if (vk.device == nullptr)
    {
        std::cerr << "could not request device." << std::endl;
        return;
    }
    std::cout << "device:  ";

    WGPULimits actual_limits = {};
    if (wgpuDeviceGetLimits(vk.device, &actual_limits) == WGPUStatus_Success)
    {
        std::cout << actual_limits.maxTextureDimension2D << " ";
        std::cout << actual_limits.maxTextureDimension3D << " ";
        std::cout << actual_limits.maxVertexBuffers << " ";
        std::cout << actual_limits.maxTextureArrayLayers << " ";
        std::cout << actual_limits.maxBindGroups << " ";
        std::cout << actual_limits.maxBindingsPerBindGroup << " ";
        std::cout << actual_limits.maxBufferSize << " ";
        std::cout << actual_limits.maxVertexAttributes << std::endl;
    }

    //depth image
    WGPUTextureDescriptor depthDesc = {};
    depthDesc.usage = WGPUTextureUsage_RenderAttachment;
    depthDesc.dimension = WGPUTextureDimension_2D;
    depthDesc.size = { (uint32_t)win.extent_x, (uint32_t)win.extent_y, 1 };
    depthDesc.format = WGPUTextureFormat_Depth32Float;
    depthDesc.mipLevelCount = 1;
    depthDesc.sampleCount = 1;
    vk.depth_image.tex = wgpuDeviceCreateTexture(vk.device, &depthDesc);
    vk.depth_image.view = wgpuTextureCreateView(vk.depth_image.tex, nullptr);

    //queue
    WGPUQueueWorkDoneCallbackInfo queue_callback_info = {};
    queue_callback_info.callback = QueueCallback;
    queue_callback_info.mode = WGPUCallbackMode_AllowSpontaneous;
    vk.queue = wgpuDeviceGetQueue(vk.device);

    ConfigSurface();

    //other stuff
    InitModels();
    vk.tex_array.tex = CreateTextureArray(512);
    LoadTextures();

    WGPUBindGroupLayout bg_layout = CreateBindGroupsLayout();
    WGPUPipelineLayoutDescriptor bg_layout_desc = {};
    bg_layout_desc.bindGroupLayoutCount = 1;
    bg_layout_desc.bindGroupLayouts = &bg_layout;
    vk.global_pipeline_layout = wgpuDeviceCreatePipelineLayout(vk.device, &bg_layout_desc);

    PipelineInfo op_info = CreatePipelineInfo(1, 1, WGPUOptionalBool_True, WGPUPrimitiveTopology_TriangleList,
        WGPUCompareFunction_Less, WGPUCullMode_None);

    PipelineInfo wire_info = CreatePipelineInfo(0, 0, WGPUOptionalBool_True, WGPUPrimitiveTopology_TriangleList,
        WGPUCompareFunction_Less, WGPUCullMode_None);

    PipelineInfo outline_info = CreatePipelineInfo(0, 1, WGPUOptionalBool_False, WGPUPrimitiveTopology_TriangleList,
        WGPUCompareFunction_LessEqual, WGPUCullMode_Front);

    PipelineInfo ui_info = CreatePipelineInfo(0, 0, WGPUOptionalBool_False, WGPUPrimitiveTopology_TriangleList,
        WGPUCompareFunction_Less, WGPUCullMode_None);

    vk.object_pipeline = CreatePipeline(object_shader, op_info);
    vk.plane_pipeline = CreatePipeline(plane_shader, op_info);
    vk.wire_pipeline = CreatePipeline(wire_shader, wire_info);
    vk.outline_pipeline = CreatePipeline(outline_shader, outline_info);
    vk.ui_pipeline = CreatePipeline(ui_shader, ui_info);

    InitializeBuffers();

    vk.global_bg = CreateBindGroups(bg_layout);

    UpdateStatic();

#ifdef __EMSCRIPTEN__
    JS_InitAudio();
    JS_LoadSound("fireball.mp3", "click");
    JS_LoadSound("moonfire.mp3", "e_cast");
    JS_LoadSound("rejuv.mp3", "rejuv");
    SetWebCursor("cursor.png");
#else
    web.host_id = 0;
    web.guest_id = 1;
#endif
}
void InitWorld()
{
    gc.cam.model = mat4_diagonal(1.0f);
    gc.cam.proj = mat4_perspective(DegToRad(27.0f), (float)win.extent_x / (float)win.extent_y, 1.0f);
    gc.cam.speed = 80.0f;
    gc.cam.pos =       { 25.0f, 10.0f, 60.0f };
    gc.cam.look_at =   { 25.0f, 26.0f, 1.0f };

    gc.world_box.min = { 2.5f, 2.5f, 0.0f };
    gc.world_box.max = { 47.5f, 47.5f, 0.0f };

    gc.player_local[web.host_id] = {};
    gc.player_local[web.guest_id] = {};

    if (web.host_id == 0)
    {
        gc.player_local[web.host_id].pos =      { 15.0f, 15.0f, 0.0f };
        gc.player_local[web.host_id].origin =   { 15.0f, 15.0f, 0.0f };

        gc.player_local[web.guest_id].pos =      { 35.0f, 35.0f, 0.0f };
        gc.player_local[web.guest_id].origin =   { 35.0f, 35.0f, 0.0f };
    }
    else
    {
        gc.player_local[web.host_id].pos =      { 35.0f, 35.0f, 0.0f };
        gc.player_local[web.host_id].origin =   { 35.0f, 35.0f, 0.0f };

        gc.player_local[web.guest_id].pos =      { 15.0f, 15.0f, 0.0f };
        gc.player_local[web.guest_id].origin =   { 15.0f, 15.0f, 0.0f };
    }

    float speed_running = 5.0f * vk.physics_dt;
    float speed_healing = 4.0f * vk.physics_dt;

    uint32_t roll_frames = (uint32_t)ceilf((1.46666670f / 3.0f) * 60.0f) - (uint32_t)10;

    for (uint32_t i = 0; i < 2; i++)
    {
        gc.player_local[i].speed             = speed_running;
        gc.player_local[i].heal_speed        = speed_healing;
        gc.player_local[i].human_mesh_index  = 1;
        gc.player_local[i].current_anim_id   = 1;
        gc.player_local[i].roll_frames       = roll_frames;
        gc.player_local[i].all_roll_frames   = roll_frames;
    }

    gc.player_local[web.host_id].instance_data.bone_offset = 0;
    gc.player_local[web.guest_id].instance_data.bone_offset = 66;

    gc.gubo.window = { (float)win.extent_x, (float)win.extent_y };

    gc.input.mouse_pos.x = win.x / 2.0f;
    gc.input.mouse_pos.y = win.y / 2.0f;

    gc.player_local[web.host_id].cylinder = {};
    gc.player_local[web.host_id].cylinder.h = 4.2f;
    gc.player_local[web.host_id].cylinder.r = 0.8f;
    gc.player_local[web.host_id].cylinder.pos = { gc.player_local[web.host_id].pos};

    gc.player_local[web.guest_id].cylinder = {};
    gc.player_local[web.guest_id].cylinder.h = 4.2f;
    gc.player_local[web.guest_id].cylinder.r = 0.8f;
    gc.player_local[web.guest_id].cylinder.pos = { gc.player_local[web.guest_id].pos };
}
