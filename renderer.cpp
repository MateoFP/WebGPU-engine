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

enum ActionKeys : uint8_t
{
    KEY_A = 1,
    KEY_S = 2,
    MBR = 3,
    MBL = 4,
    KEY_F = 5,
    KEY_D = 6,
    KEY_Q = 7,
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
    IS_CASTING = 1 << 2,
    IS_ROLLING = 1 << 3,
    IS_HEALING = 1 << 4,
    IS_Q_CHARGING = 1 << 5, 
    IS_Q_FLYING = 1 << 6,
    IS_Q_LANDED = 1 << 7,
};
enum in_opcode : uint8_t
{
    PONG = 50,
    LOBBY_DESTROYED = 51,
    LOBBY_CODE = 52,
    SERVER_STATE = 55,
};
enum out_opcode : uint8_t
{
    PING = 10,
    CREATE_CLIENT = 11,
    FIND_LOBBY = 12,
    PLAYER_INPUT = 13,
};

EngineContext vk = {};
WindowContext win = {};
GameContext gc = {};
WebContext web = {};
GUBO gubo = {};
Input input = {};
Camera cam = {};
Entity player[2] = {};
BoundingBox world_box = {};

const char* yellow = "#f39c12";
const char* red = "#ff4444";

ServerPlayerState player_states[2];

#ifdef __EMSCRIPTEN__
EM_JS(void, JS_ShowLobbyLink, (const char* code_ptr),
    {
        const code = UTF8ToString(code_ptr);

        document.getElementById("generator-section").style.display = "none";
        document.getElementById("link-section").style.display = "block";

        const input = document.getElementById("invite-link-input");
        input.value = "https://pker.io/?code=" + code;
    });

EM_JS(void, JS_StartLobby, (),
    {
        const lobbyUi = document.getElementById("lobby-ui");
        if (lobbyUi) 
        {
            lobbyUi.style.display = "none";
        }
        _StartLobby();
    });

EM_JS(void, JS_CloseSocket, (),
    {
        document.getElementById("invite-link-input").style.display = "none";
        document.getElementById("copy-btn").style.display = "none";
        document.getElementById("generator-section").style.display = "none";
        if (globalThis.pkerSocket) 
        {
            globalThis.pkerSocket.close(1000, "Lobby destroyed.");
            globalThis.pkerSocket = null;
        }
    });

EM_JS(void, JS_PresentError, (const char* error_msg, const char* msg_color),
    {
        window.fatalErrorOccurred = true;

        const message = UTF8ToString(error_msg);
        const color = UTF8ToString(msg_color);

        console.error("Fatal Error:", message);

        const connectingSec = document.getElementById("connecting-section");
        const statusText = document.getElementById("connecting-status");
        const genSec = document.getElementById("generator-section");
        const lobbyUi = document.getElementById("lobby-ui");

        if (connectingSec)
        {
            connectingSec.style.display = "block";
        }
        if (statusText)
        {
            statusText.innerText = message;
            statusText.style.color = color;
        }
        if (genSec)
        {
            genSec.style.display = "none";
        }
        if (lobbyUi)
        {
            lobbyUi.style.display = "block";
        }
    });


extern "C"
{
    EMSCRIPTEN_KEEPALIVE
        void SetLocalID(uint8_t local_id)
    {
        web.local_id = local_id;

        if (local_id == 0)
        {
            web.enemy_id = 1;
        }
        else
        {
            web.enemy_id = 0;
        }
    }

    EMSCRIPTEN_KEEPALIVE
        void StartLobby()
    {
        gc.paused = false;
    }

    EMSCRIPTEN_KEEPALIVE
        void ProcessServerState(uint8_t* data, size_t len)
    {
        if (len < sizeof(WorldStateHeader)) return;
        size_t offset = 0;

        WorldStateHeader header;
        std::memcpy(&header, data + offset, sizeof(WorldStateHeader));
        offset += sizeof(WorldStateHeader);
        web.since_last_packet = 0.0f;
        for (int i = 0; i < header.player_count; i++)
        {
            if (offset + sizeof(ServerPlayerState) > len) break;

            ServerPlayerState player_state;
            std::memcpy(&player_state, data + offset, sizeof(ServerPlayerState));
            offset += sizeof(ServerPlayerState);

            player[player_state.player_id].pos_prev = player[player_state.player_id].pos_curr;
            player_states[player_state.player_id].x = player_state.x;
            player_states[player_state.player_id].y = player_state.y;
            player_states[player_state.player_id].dx = player_state.dx;
            player_states[player_state.player_id].dy = player_state.dy;
            player_states[player_state.player_id].qx = player_state.qx;
            player_states[player_state.player_id].qy = player_state.qy;
            player_states[player_state.player_id].qz = player_state.qz;
            player_states[player_state.player_id].hp = player_state.hp;
            player_states[player_state.player_id].status_flags = player_state.status_flags;
            // g_client_players[player_state.player_id].last_server_tick = header.server_tick;
        }
    }

    EMSCRIPTEN_KEEPALIVE
        void FocusCanvas()
    {
        emscripten_run_script("document.getElementById('canvas').focus();");
    }

    EMSCRIPTEN_KEEPALIVE
        void SetCursor(const char* path)
    {
        EM_ASM({
                var pathStr = UTF8ToString($0);
                var x = $1;
                var y = $2;
                var canvas = Module['canvas'] || document.getElementById('canvas') || document.querySelector('canvas');
                if (canvas)
                {
                    canvas.style.cursor = 'url("' + pathStr + '") ' + x + ' ' + y + ', auto';
                }
                else
                {
                    console.error("SetCursor: could not find HTML canvas element\n");
            } }, path, 6, 1);
    }

    EMSCRIPTEN_KEEPALIVE
        void OnEstablishedConnection()
    {
        web.Connected = true;
    }

    EMSCRIPTEN_KEEPALIVE
        void OnLostConnection()
    {
        web.Connected = false;
        gc.paused = true;
    }

    EMSCRIPTEN_KEEPALIVE
        void OnReceiveServerPacket(uint8_t* data, size_t byte_length)
    {
        if (byte_length == 0) return;

        uint8_t opcode = data[0];

        switch (opcode)
        {
            case PING:
            {
                if (byte_length >= sizeof(9)) //PingPacket is 9 
                {
                    static float target_ping = 15.0f;

                    double sent_timestamp;
                    std::memcpy(&sent_timestamp, data + 1, sizeof(double));

                    double now = glfwGetTime();
                    double difference = now - sent_timestamp;
                    web.raw_ping = difference * 1000.0;

                    printf("raw ping    = %.2f\n", web.raw_ping);
                }
            } break;
            case LOBBY_CODE:
            {
                std::string lobby_code(reinterpret_cast<char*>(data + 1), byte_length - 1);
                JS_ShowLobbyLink(lobby_code.c_str());
            } break;
            case SERVER_STATE:
            {
                if (web.has_match_started == false)
                {
                    web.has_match_started = true;
                    JS_StartLobby();
                }
                ProcessServerState(data, byte_length);
            } break;
            case LOBBY_DESTROYED:
            {
                JS_CloseSocket();
                web.Connected = false;
                gc.paused = true;
                JS_PresentError("Lobby closed.", yellow);
            } break;
            default:
            {
            } break;
        }
    }
}
EM_JS(void, JS_InitAudio, (),
    {
        window.audioCtx = new (window.AudioContext || window.webkitAudioContext)();
        window.audioBuffers = {};

        const audioCtx = new (window.AudioContext || window.webkitAudioContext)();
        const oscillator = audioCtx.createOscillator();
        const gainNode = audioCtx.createGain();

        gainNode.gain.value = 0.00001; 
        oscillator.connect(gainNode);
        gainNode.connect(audioCtx.destination);
        oscillator.start();
    });
EM_JS(void, JS_LoadSound, (const char* url_ptr, const char* name_ptr),
    {
        var url = UTF8ToString(url_ptr);
        var name = UTF8ToString(name_ptr);

        fetch(url)
            .then(function(response)
            {
                return response.arrayBuffer();
            })
            .then(function(data)
            {
                return window.audioCtx.decodeAudioData(data);
            })
            .then(function(buffer)
            {
                window.audioBuffers[name] = buffer;
                console.log("audio:", name);
            })
            .catch (function(err)
            {
                console.error("Audio load failed:", err);
            });
    });
EM_JS(void, JS_PlaySound, (const char* name_ptr, float volume),
    {
        const name = UTF8ToString(name_ptr);
        const buffer = window.audioBuffers[name];

        if (!buffer)
        {
            console.warn("Sound not loaded yet:", name);
            return;
        }

        if (window.audioCtx.state == 'suspended')
        {
            window.audioCtx.resume();
        }

        const source = window.audioCtx.createBufferSource();
        source.buffer = buffer;

        const gainNode = window.audioCtx.createGain();
        gainNode.gain.value = volume;

        source.connect(gainNode);
        gainNode.connect(window.audioCtx.destination);

        source.start(0);
    });
EM_JS(void, JS_PlayMusic, (const char* name_ptr, float volume),
{
        var name = UTF8ToString(name_ptr);
        var buffer = window.audioBuffers[name];
        if (!buffer) return;

        if (window.currentBgmSource)
        {
            try { window.currentBgmSource.stop(); }
            catch (e) {}
        }

        if (window.audioCtx.state == 'suspended')
        {
            window.audioCtx.resume();
        }

        var source = window.audioCtx.createBufferSource();
        source.buffer = buffer;
        source.loop = true;

        var gainNode = window.audioCtx.createGain();
        gainNode.gain.value = volume;
        window.bgmGainNode = gainNode;

        source.connect(gainNode);
        gainNode.connect(window.audioCtx.destination);
        source.start(0);

        window.currentBgmSource = source;
});
EM_JS(bool, JS_IsSoundLoaded, (const char* name_ptr),
{
        var name = UTF8ToString(name_ptr);
        return !!window.audioBuffers[name];
});
EM_JS(void, JS_ConnectToServer, (), 
{
    if (globalThis.pkerSocket && (globalThis.pkerSocket.readyState == WebSocket.CONNECTING || globalThis.pkerSocket.readyState == WebSocket.OPEN))
    {
        return;
    }

    console.log("Connecting to server.");
    globalThis.pkerSocket = new WebSocket("wss://game.pker.io:8443", "tcp-protocol");
    globalThis.pkerSocket.binaryType = "arraybuffer";

    const urlParams = new URLSearchParams(window.location.search);
    const targetCode = urlParams.get('code');

    globalThis.pkerSocket.onopen = () => 
    {
        console.log("Connected to OCI server!");

        if (!targetCode)
        {
            document.getElementById("generator-section").style.display = "block";
            document.getElementById("connecting-section").style.display = "none";

            _SetLocalID(0);
        }
        else
        {
            _SetLocalID(1);

            document.getElementById("invite-link-input").style.display = "none";
            document.getElementById("copy-btn").style.display = "none";
            document.getElementById("generator-section").style.display = "none";

            const encoder = new TextEncoder();
            const codeBytes = encoder.encode(targetCode);

            if (globalThis.pkerSocket && globalThis.pkerSocket.readyState == WebSocket.OPEN)
            {
                const FIND_LOBBY = 12;
                const packet = new Uint8Array(1 + codeBytes.length);
                packet[0] = FIND_LOBBY;
                packet.set(codeBytes, 1);

                globalThis.pkerSocket.send(packet);
                console.log("Sent Lobby Code.\n");
                window.history.replaceState({}, document.title, window.location.pathname);
            }
        }

        _OnEstablishedConnection();
    };

    globalThis.pkerSocket.onmessage = (event) => 
    {
        const sourceArray = new Uint8Array(event.data);
        const bufferPtr = _malloc(sourceArray.byteLength);
        HEAPU8.set(sourceArray, bufferPtr);
        _OnReceiveServerPacket(bufferPtr, sourceArray.byteLength);
        _free(bufferPtr);
    };

    globalThis.pkerSocket.onclose = (event) => 
    {
        if (window.fatalErrorOccurred) return;

        console.warn("Connection closed. Code:", event.code, "Reason:", event.reason);

        const connectingSec = document.getElementById("connecting-section");
        const statusText = document.getElementById("connecting-status");
        const genSec = document.getElementById("generator-section");
        const lobbyUi = document.getElementById("lobby-ui");

        if (connectingSec) 
        {
            connectingSec.style.display = "block";
        }
        if (statusText) 
        {
            statusText.innerText = "Disconnected from server. Ctrl + R to reload.";
        }
        if (genSec) 
        {
            genSec.style.display = "none";
        }
        if (lobbyUi) 
        {
            lobbyUi.style.display = "block"; 
        }

        _OnLostConnection(); 
        JS_CloseSocket();
    };

    globalThis.pkerSocket.onerror = (error) => 
    {
        console.error("WebSocket error encountered:", error);
    };
});
EM_JS(void, JS_SendInput, (float x, float y, uint8_t action_key, uint8_t key_flags, uint8_t target_id),
    {
        const PLAYER_INPUT = 13;
        if (!globalThis.input_buffer)
        {
            globalThis.input_buffer = new ArrayBuffer(12);
            globalThis.input_view = new DataView(globalThis.input_buffer);
            globalThis.input_view.setUint8(0, PLAYER_INPUT);
        }

        globalThis.input_view.setFloat32(1, x, true);
        globalThis.input_view.setFloat32(5, y, true);
        globalThis.input_view.setUint8(9, action_key);
        globalThis.input_view.setUint8(10, key_flags);
        globalThis.input_view.setUint8(11, target_id);

        if (globalThis.pkerSocket && globalThis.pkerSocket.readyState == WebSocket.OPEN)
        {
            globalThis.pkerSocket.send(globalThis.input_buffer);
        }
    });
EM_JS(void, JS_Ping, (double current_time),
    {
        const PING = 10;

        if (!globalThis.ping_buffer) 
        {
            globalThis.ping_buffer = new ArrayBuffer(9);
            globalThis.ping_view = new DataView(globalThis.ping_buffer);
            globalThis.ping_view.setUint8(0, PING);
        }

        globalThis.ping_view.setFloat64(1, current_time, true);

        if (globalThis.pkerSocket && globalThis.pkerSocket.readyState == WebSocket.OPEN)
        {
            globalThis.pkerSocket.send(globalThis.ping_buffer);
        }
    });

EM_JS(void, JS_InitPage, (),
    {
        const copyBtn = document.getElementById("copy-btn");
        if (copyBtn) 
        {
            copyBtn.onclick = () => 
            {
                const input = document.getElementById("invite-link-input");
                navigator.clipboard.writeText(input.value).then(() => 
                {
                    copyBtn.innerText = "Copied";
                    copyBtn.disabled = true;
                });
            };
        }

        const genBtn = document.getElementById("generate-btn");
        if (genBtn) 
        {
            genBtn.onclick = () => 
            {
                genBtn.innerText = "Creating...";
                genBtn.disabled = true;

                if (globalThis.pkerSocket && globalThis.pkerSocket.readyState == WebSocket.OPEN) 
                {
                    const CREATE_CLIENT = 11;
                    const packet = new Uint8Array([CREATE_CLIENT]);
                    globalThis.pkerSocket.send(packet);
                }
            };
        }

        const canvas = document.getElementById('canvas');
        if (canvas)
        {
            canvas.onclick = () =>
            {
                if (window.audioCtx && window.audioCtx.state == 'suspended')
                {
                    window.audioCtx.resume();
                }
                canvas.onclick = null;
            };
        }

        document.addEventListener("visibilitychange", function()
        {
            if (typeof _PauseGame == 'function')
            {
                if (document.hidden)
                {
                    _PauseGame(1);
                }
                else
                {
                    _PauseGame(0);
                }
            }
        });
    });
#endif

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
mat4 TSR(v3 translate, float scale, float angle)
{
    mat4 result = mat4_diagonal(1.0f);

    mat4 scale_mat = mat4_scale({ scale, scale, scale });
    mat4 rotate_mat = mat4_rotate_RH(angle, { 0.0f, 0.0f, 1.0f });
    mat4 translate_mat = mat4_translate({ translate.x, translate.y, translate.z });

    result = mat4_multiply(translate_mat, mat4_multiply(rotate_mat, scale_mat));

    return result;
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
void UpdateStatic()
{
    ModelMeshes& model2 = vk.model_meshes[1];
    vk.model_meshes[1].active_instances = 2;

    for (uint32_t i = 0; i < model2.submesh_count; ++i)
    {
        vk.indirect_cmds[model2.submesh_index + i].instance_count = model2.active_instances;
    }

    size_t indirect_upload_size = sizeof(DrawIndexedIndirectCommand) * 100;
    wgpuQueueWriteBuffer(vk.queue, vk.indirect_buffer.buffer, 0, vk.indirect_cmds, indirect_upload_size);

    vk.instance_data[0].matrix = TSR({ 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f);
    vk.instance_data[0].id = 1;
    vk.instance_data[0].skinned = 0;
    vk.instance_data[0].color = { 0.5f, 0.5f, 0.5f, 1.0f };

    size_t instance_upload_size = sizeof(InstanceData) * 1;
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, 0, vk.instance_data, instance_upload_size);
}

void WriteLargeBarEnemy(v3 pos, float height, float hp)
{
    uint32_t offset = vk.active_ui;

    v2 bar = WorldToScreen({ pos.x, pos.y, pos.z + height }, gubo.projView);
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

    v2 bar = WorldToScreen({ pos.x, pos.y, pos.z + height }, gubo.projView);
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

    v2 bar = WorldToScreen({ pos.x, pos.y, pos.z + height }, gubo.projView);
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
    ModelMeshes* mesh = entity->model_mesh;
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
void CheckAnimationEvents(Entity* entity, float delta)
{
    if (entity->anim_time < 0.1f)
    {
        entity->triggered_this_loop = false;
    }

    if ((!entity->triggered_this_loop) && (entity->anim_time >= entity->trigger_time) && (entity->current_anim_id == 3))
    {
        entity->autos.moving = true;
#ifdef __EMSCRIPTEN__
        JS_PlaySound("click", 0.015f);
#endif
        entity->triggered_this_loop = true;
    }
#ifndef __EMSCRIPTEN__
    else if(entity->current_anim_id == 2)
    {
        static float rolling_counter = 0.0f;
        rolling_counter += vk.physics_dt;
        if (rolling_counter > 0.3f)
        {
            player_states[web.local_id].status_flags &= ~IS_ROLLING;
            rolling_counter = 0.0f;
        }
    }
    else if (entity->current_anim_id == 5)
    {
        static float spell_counter = 0.0f;
        spell_counter += vk.physics_dt;
        if (spell_counter > 1.0f)
        {
            player_states[web.local_id].status_flags &= ~IS_Q_LANDED;
            spell_counter = 0.0f;
        }
    }
#endif
}
void SetEntityAnimation(Entity* entity, uint32_t new_anim_id, bool loop)
{
    if (entity->current_anim_id != new_anim_id)
    {
        entity->prev_anim_id = entity->current_anim_id;
        entity->prev_anim_time = entity->anim_time;

        entity->current_anim_id = new_anim_id;
        entity->anim_time = 0.0;
        entity->is_looping = loop;

        entity->blend_weight = 0.0f;
    }
}
void SampleBakedAnimation(ModelMeshes* mesh, int anim_id, double time, bool is_looping, std::vector<mat4>& dest_bones)
{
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
    ModelMeshes* mesh = player->model_mesh;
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

void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{   
    switch (key)
    {
        case GLFW_KEY_Q: 
        {
            if (action == GLFW_PRESS)
            {
                if (player[web.local_id].q_spell.cd > 0.0f) break;

                if (player_states[web.local_id].status_flags & IS_Q_CHARGING)
                {
                    input.collision = GetRayCollisionBox(input.ray, world_box);
                    if (!input.collision.hit) break;
                    player[web.local_id].moving = false;
                    player[web.local_id].q_spell.cd = 12.0f;
                    player[web.local_id].q_spell.dest = input.collision.point;
                    player[web.local_id].q_spell.dest.z = -1.0f;
                    player[web.local_id].angle = (atan2f(player[web.local_id].q_spell.dest.y, player[web.local_id].q_spell.dest.x)) + 1.5708;
                    #ifdef __EMSCRIPTEN__
                    JS_SendInput(input.collision.point.x, input.collision.point.y, KEY_Q, PRESSED, 2);
                    #endif   
                }
                else
                {
                    player[web.local_id].q_spell.size = 0.0f; 
                    #ifdef __EMSCRIPTEN__
                    JS_SendInput(0.0f, 0.0f, KEY_Q, PRESSED, 2);
                    #endif
                }
            }
        } break;
        case GLFW_KEY_W:
        {

        } break;
        case GLFW_KEY_E:
        {

        } break;
        case GLFW_KEY_R:
        {

        } break;
        case GLFW_KEY_D:
        {
            if (action == GLFW_PRESS)
            {
                if (player[web.local_id].heal_cd > 0.0f) break;
                player[web.local_id].heal_cd = 12.0f;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(0.0f, 0.0f, KEY_D, PRESSED, 2);
                #endif       
            }
        } break;
        case GLFW_KEY_F:
        {
            if (action == GLFW_PRESS)
            {
                if (player[web.local_id].roll_cd > 0.0f) break;
                if (v2_distance({ player[web.local_id].dest.x, player[web.local_id].dest.y },
                    { player[web.local_id].pos_curr.x, player[web.local_id].pos_curr.y }) < 0.1f) break;
                player[web.local_id].roll_cd = 3.0f;

                #ifdef __EMSCRIPTEN__
                JS_SendInput(player[web.local_id].dest.x, player[web.local_id].dest.y, KEY_F, PRESSED, 2);
                #else                
                player_states[web.local_id].status_flags |= IS_ROLLING;
                player_states[web.local_id].status_flags |= IS_MOVING;
                player[web.local_id].moving = true;
                player_states[web.local_id].status_flags &= ~IS_CASTING;
                #endif  
            }
        } break;
        case GLFW_KEY_S:
        {
            if (action == GLFW_PRESS)
            {
                #ifdef __EMSCRIPTEN__
                JS_SendInput(0.0f, 0.0f, KEY_S, PRESSED, 2);
                #else                
                player_states[web.local_id].status_flags &= ~IS_MOVING;
                #endif  
            }
        } break;
        case GLFW_KEY_B:
        {
            if (action == GLFW_PRESS)
            {
                 if (gubo.debug)
                 {
                     gubo.debug = 0;
                 }
                 else { gubo.debug = 1; }
            }
        } break;
        case GLFW_KEY_SPACE:
        {
            if (action == GLFW_PRESS)
            {
                input.spacebar.ended_down = true;
            }
            else if (action == GLFW_RELEASE)
            {
                input.spacebar.ended_down = false;
            }
        } break;
        case GLFW_KEY_A:
        {
            if (action == GLFW_PRESS)
            {
                if (input.a.pressed == true)
                {
                    input.a.pressed = false;
                }
                else
                {
                    input.a.pressed = true;
                }
            }
        } break;
    }
}
void CursorPosCallback(GLFWwindow* window, double x, double y)
{
    input.mouse_pos.x = clamp(x, 0.0f, win.extent_x - 20.0f);
    input.mouse_pos.y = clamp(y, 0.0f, win.extent_y - 20.0f);
}
void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    switch (button)
    {
        case GLFW_MOUSE_BUTTON_RIGHT:
        {
            if (action == GLFW_PRESS)
            {
                input.a.pressed = false;
                input.collision = GetRayCollisionBox(input.ray, player[web.enemy_id].bb);
                if (input.collision.hit)
                {
                    player[web.local_id].dest = input.collision.point;
                    #ifdef __EMSCRIPTEN__
                    JS_SendInput(player[web.local_id].dest.x, player[web.local_id].dest.y, MBR, PRESSED, web.enemy_id);
                    #else       
                    player_states[web.local_id].status_flags |= IS_CASTING;
                    player_states[web.local_id].status_flags &= ~IS_MOVING;
                    #endif 
                    vk.dest_circle = false;
                }
                else if(!input.collision.hit)
                {
                    input.collision = GetRayCollisionBox(input.ray, world_box);
                    if (!input.collision.hit) break;
                    player[web.local_id].dest = input.collision.point;
                    #ifdef __EMSCRIPTEN__
                    JS_SendInput(player[web.local_id].dest.x, player[web.local_id].dest.y, MBR, PRESSED, 2);
                    #else
                    player_states[web.local_id].status_flags |= IS_MOVING;
                    player_states[web.local_id].status_flags &= ~IS_CASTING;
                    #endif  
                    vk.dest_circle = true;
                    vk.dest_timer = 0.0f;
                }
            }
        } break;
        case GLFW_MOUSE_BUTTON_LEFT:
        {
            if (action == GLFW_PRESS)
            {
                if (input.a.pressed)
                {
                    input.a.pressed = false;
                    vk.dest_circle = false;
                    input.collision = GetRayCollisionBox(input.ray, player[web.enemy_id].bb);
                    if (input.collision.hit)
                    {
                        player[web.local_id].dest = input.collision.point;
                        player[web.local_id].angle = (atan2f(player[web.local_id].movement.y, player[web.local_id].movement.x)) + 1.5708;

                        #ifdef __EMSCRIPTEN__
                        JS_SendInput(player[web.local_id].dest.x, player[web.local_id].dest.y, MBR, PRESSED, web.enemy_id);
                        #endif 
                    }
                }
            }
        } break;
    }
}
void FocusCallback(GLFWwindow* window, int focused)
{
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
    LoadTexture("assets/tree.png", offset);
    offset++;
    LoadTexture("assets/player_red.png", offset);
    offset++;
    LoadTexture("assets/atlas_ui.png", offset);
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
    //gubo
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
    wgpuQueueWriteBuffer(vk.queue, vk.gubo_buffer.buffer, 0, &gubo, vk.gubo_buffer.size);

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

            ufbx_evaluate_opts opts = { 0 };
            ufbx_scene* eval = ufbx_evaluate_scene(model_mesh->anim_scene, anim, time, &opts, NULL);

            baked.frames[f].bone_matrices.resize(skin->clusters.count);

            for (size_t b = 0; b < skin->clusters.count; ++b)
            {
                ufbx_skin_cluster* cluster = skin->clusters.data[b];
                const char* bone_name = cluster->bone_node->name.data;
                ufbx_node* anim_eval_node = ufbx_find_node(eval, bone_name);

                ufbx_matrix skin_mat;
                if (anim_eval_node)
                {
                    ufbx_matrix bone_world = anim_eval_node->node_to_world;
                    skin_mat = ufbx_matrix_mul(&bone_world, &cluster->geometry_to_bone);
                }
                else
                {
                    skin_mat = ufbx_matrix_mul(&cluster->bone_node->node_to_world, &cluster->geometry_to_bone);
                }

                mat4 bones = {};
                bones.column[0] = { (float)skin_mat.cols[0].x, (float)skin_mat.cols[0].y, (float)skin_mat.cols[0].z, 0.0f };
                bones.column[1] = { (float)skin_mat.cols[1].x, (float)skin_mat.cols[1].y, (float)skin_mat.cols[1].z, 0.0f };
                bones.column[2] = { (float)skin_mat.cols[2].x, (float)skin_mat.cols[2].y, (float)skin_mat.cols[2].z, 0.0f };
                bones.column[3] = { (float)skin_mat.cols[3].x, (float)skin_mat.cols[3].y, (float)skin_mat.cols[3].z, 1.0f };

                baked.frames[f].bone_matrices[b] = bones;
            }
            ufbx_free_scene(eval);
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
                    my_vertex.uv.y = 1.0 - (float)uv.y;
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
void LoadAnimations(ModelMeshes* model)
{
    ufbx_load_opts opts =
    {
        .target_axes = ufbx_axes_right_handed_z_up,
        .target_unit_meters = 1.0f,
    };

    ufbx_error error;
    model->anim_scene = ufbx_load_file("assets/player.fbx", &opts, &error);
    if (!model->anim_scene)
    {
        fprintf(stderr, "failed to load scene: %s\n", error.description.data);
    }

    if (model->anim_scene->anim_stacks.count > 0)
    {
        model->animation[0] = model->anim_scene->anim_stacks.data[0]->anim;  //tpose
        model->animation[1] = model->anim_scene->anim_stacks.data[9]->anim;  //idle
        model->animation[2] = model->anim_scene->anim_stacks.data[27]->anim; //roll
        model->animation[3] = model->anim_scene->anim_stacks.data[24]->anim; //punch
        model->animation[4] = model->anim_scene->anim_stacks.data[36]->anim; //run
        model->animation[5] = model->anim_scene->anim_stacks.data[34]->anim; //spell
        model->animation[6] = model->anim_scene->anim_stacks.data[4]->anim;  //death
        model->animation[7] = model->anim_scene->anim_stacks.data[3]->anim;  //healing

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
    InitModel("assets/female.fbx", 2, offset);

    LoadAnimations(&vk.model_meshes[1]);
    BakeModelAnimations(&vk.model_meshes[1]);
}

void UploadGPU()
{
    cam.view = mat4_look_at(cam.pos, cam.look_at, { 0.0f, 0.0f, 1.0f });
    gubo.projView = mat4_multiply(cam.proj, cam.view);
    wgpuQueueWriteBuffer(vk.queue, vk.gubo_buffer.buffer, 0, &gubo, sizeof(gubo));

    float alpha = web.since_last_packet / web.server_tick;
    if (alpha > 1.0f) alpha = 1.0f;

    player[web.local_id].render_pos = v3_lerp(player[web.local_id].pos_prev, player[web.local_id].pos_curr, alpha);

    vk.instance_data[vk.model_meshes[1].base_instance].matrix = TSR({ player[web.local_id].pos_curr.x,
                                                                      player[web.local_id].pos_curr.y, 0.2f }, 2.20f, player[web.local_id].angle);
    vk.instance_data[vk.model_meshes[1].base_instance].id = 3;
    vk.instance_data[vk.model_meshes[1].base_instance].skinned = 1;
    vk.instance_data[vk.model_meshes[1].base_instance].bone_offset = 0;
    vk.instance_data[vk.model_meshes[1].base_instance].color = { 0.0f, 0.0f, 0.0f , 1.0f };

    player[web.enemy_id].render_pos = v3_lerp(player[web.enemy_id].pos_prev, player[web.enemy_id].pos_curr, alpha);

    vk.instance_data[vk.model_meshes[1].base_instance + 1].matrix = TSR({ player[web.enemy_id].render_pos.x,
                                                                          player[web.enemy_id].render_pos.y, 0.2f }, 2.20f, player[web.enemy_id].angle);
    vk.instance_data[vk.model_meshes[1].base_instance + 1].id = 5;
    vk.instance_data[vk.model_meshes[1].base_instance + 1].skinned = 1;
    vk.instance_data[vk.model_meshes[1].base_instance + 1].bone_offset = 66;
    vk.instance_data[vk.model_meshes[1].base_instance + 1].color = { 0.0f, 0.0f, 0.0f , 1.0f };

    size_t start_index = vk.model_meshes[1].base_instance;
    uint64_t gpu_byte_offset = start_index * sizeof(InstanceData);
    size_t instance_upload_size = sizeof(InstanceData) * 2;
    const void* cpu_data_pointer = &vk.instance_data[start_index];
    wgpuQueueWriteBuffer(vk.queue, vk.instance_buffer.buffer, gpu_byte_offset, cpu_data_pointer, instance_upload_size);

#ifdef __EMSCRIPTEN__
    player[web.local_id].hp = player_states[web.local_id].hp;
    if (player_states[web.local_id].hp == 0.0f)
    {
        player[web.local_id].hp = 100.0f;
    }

    player[web.enemy_id].hp = player_states[web.enemy_id].hp;
    if (player_states[web.enemy_id].hp == 0.0f)
    {
        player[web.enemy_id].hp = 100.0f;
    }
#endif
    vk.active_ui = 0;
    //WriteSmallBar(minion.position, 1.0f);
    WriteLargeBarEnemy(player[web.enemy_id].pos_curr, 3.7f, player[web.enemy_id].hp);
    WriteLargeBar(player[web.local_id].pos_curr, 3.7f, player[web.local_id].hp);

    float ability_ui_x = (win.x / 2.0f) - 159.0f;
    float ability_ui_y = win.y - (win.y / 8.5f);
    v2 heal_ui_pos = { ability_ui_x + 212.0f, ability_ui_y };
    v2 roll_ui_pos = { ability_ui_x + 265.0f, ability_ui_y };

    if (player[web.local_id].q_spell.cd == 0.0f)      WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 0.0f, 460.0f });
    else if (player[web.local_id].q_spell.cd < 3.0f && player[web.local_id].q_spell.cd > 2.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 106.0f, 354.0f });
    else if (player[web.local_id].q_spell.cd < 2.0f && player[web.local_id].q_spell.cd > 1.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 53.0f, 354.0f });
    else if (player[web.local_id].q_spell.cd < 1.0f && player[web.local_id].q_spell.cd > 0.0f) WriteAbilityUI({ ability_ui_x, ability_ui_y }, { 0.0f, 354.0f });

    WriteAbilityUI({ ability_ui_x + 53.0f,  ability_ui_y }, { 53.0f, 460.0f });
    WriteAbilityUI({ ability_ui_x + 106.0f, ability_ui_y }, { 106.0f, 460.0f });
    WriteAbilityUI({ ability_ui_x + 159.0f, ability_ui_y }, { 159.0f, 460.0f });

    if (player[web.local_id].heal_cd == 0.0f) WriteAbilityUI({ heal_ui_pos }, { 212.0f, 460.0f });
    else if (player[web.local_id].heal_cd < 3.0f && player[web.local_id].heal_cd > 2.0f) WriteAbilityUI({ heal_ui_pos }, { 106.0f, 354.0f });
    else if (player[web.local_id].heal_cd < 2.0f && player[web.local_id].heal_cd > 1.0f) WriteAbilityUI({ heal_ui_pos }, { 53.0f, 354.0f });
    else if (player[web.local_id].heal_cd < 1.0f && player[web.local_id].heal_cd > 0.0f) WriteAbilityUI({ heal_ui_pos }, { 0.0f, 354.0f });

    if (player[web.local_id].roll_cd == 0.0f) WriteAbilityUI({ roll_ui_pos }, { 265.0f, 460.0f });
    else if (player[web.local_id].roll_cd < 3.0f && player[web.local_id].roll_cd > 2.0f) WriteAbilityUI({ roll_ui_pos }, { 106.0f, 354.0f });
    else if (player[web.local_id].roll_cd < 2.0f && player[web.local_id].roll_cd > 1.0f) WriteAbilityUI({ roll_ui_pos }, { 53.0f, 354.0f });
    else if (player[web.local_id].roll_cd < 1.0f && player[web.local_id].roll_cd > 0.0f) WriteAbilityUI({ roll_ui_pos }, { 0.0f, 354.0f });

    size_t ui_upload_size = sizeof(InstanceDataUI) * vk.active_ui;
    wgpuQueueWriteBuffer(vk.queue, vk.instance_ui_buffer.buffer, 0, vk.instance_data_ui, ui_upload_size);

    float offset = 1.5f;
    float o_auto = 0.12f;

    player[web.local_id].bb.max = { player[web.local_id].pos_curr.x + offset, player[web.local_id].pos_curr.y + offset, player[web.local_id].pos_curr.z + 2.7f };
    player[web.local_id].bb.min = { player[web.local_id].pos_curr.x - offset, player[web.local_id].pos_curr.y - offset, player[web.local_id].pos_curr.z };

    player[web.enemy_id].bb.max = { player[web.enemy_id].pos_curr.x + offset, player[web.enemy_id].pos_curr.y + offset, player[web.enemy_id].pos_curr.z + 2.7f };
    player[web.enemy_id].bb.min = { player[web.enemy_id].pos_curr.x - offset, player[web.enemy_id].pos_curr.y - offset, player[web.enemy_id].pos_curr.z };

    player[web.local_id].autos.bb.min = { player[web.local_id].autos.position.x - o_auto,  player[web.local_id].autos.position.y - o_auto,  player[web.local_id].autos.position.z + 4.0f };
    player[web.local_id].autos.bb.max = { player[web.local_id].autos.position.x + o_auto,  player[web.local_id].autos.position.y + o_auto,  player[web.local_id].autos.position.z + 4.2f };

    player[web.enemy_id].autos.bb.min = { player[web.enemy_id].autos.position.x - o_auto,  player[web.enemy_id].autos.position.y - o_auto,  player[web.enemy_id].autos.position.z + 4.0f };
    player[web.enemy_id].autos.bb.max = { player[web.enemy_id].autos.position.x + o_auto,  player[web.enemy_id].autos.position.y + o_auto,  player[web.enemy_id].autos.position.z + 4.2f };

    vk.instance_data_wire[0].max = { player[web.local_id].autos.bb.max.x, player[web.local_id].autos.bb.max.y, player[web.local_id].autos.bb.max.z , 0.0f };
    vk.instance_data_wire[0].min = { player[web.local_id].autos.bb.min.x, player[web.local_id].autos.bb.min.y, player[web.local_id].autos.bb.min.z , 0.0f };
    vk.instance_data_wire[0].color = { 1.0f, 0.0f, 0.0f, 1.0f };
    vk.instance_data_wire[0].id = 0;

    vk.instance_data_wire[1].max = { player[web.enemy_id].autos.bb.max.x, player[web.enemy_id].autos.bb.max.y, player[web.enemy_id].autos.bb.max.z , 0.0f };
    vk.instance_data_wire[1].min = { player[web.enemy_id].autos.bb.min.x, player[web.enemy_id].autos.bb.min.y, player[web.enemy_id].autos.bb.min.z , 0.0f };
    vk.instance_data_wire[1].color = { 1.0f, 0.0f, 0.0f, 1.0f };
    vk.instance_data_wire[1].id = 0;

    float mbr_opacity = 0.0f;
    const float animation_duration = 0.20f;

    if (vk.dest_circle)
    {
        vk.dest_timer += vk.physics_dt;
        mbr_opacity = 0.4f;

        float progress = vk.dest_timer / animation_duration;
        if (progress > 1.0f)
        {
            progress = 1.0f;
            vk.dest_circle = false; 
        }

        float current_radius = 1.0f * (1.0f - progress);

        vk.instance_data_wire[2].max = {
            player[web.local_id].dest.x + current_radius,
            player[web.local_id].dest.y + current_radius,
            0.05f,
            0.12f 
        };
        vk.instance_data_wire[2].min = {
            player[web.local_id].dest.x - current_radius,
            player[web.local_id].dest.y - current_radius,
            0.05f,
            0.0f
        };
    }
    else
    {
        mbr_opacity = 0.0f;

        float default_radius = 1.0f;
        vk.instance_data_wire[2].max = {
            player[web.local_id].dest.x + default_radius,
            player[web.local_id].dest.y + default_radius,
            0.05f,
            0.12f
        };
        vk.instance_data_wire[2].min = {
            player[web.local_id].dest.x - default_radius,
            player[web.local_id].dest.y - default_radius,
            0.05f,
            0.0f
        };
    }
    vk.instance_data_wire[2].color = { 0.0f, 1.0f, 0.0f, mbr_opacity };
    vk.instance_data_wire[2].id = 1;

    float a_opacity = 0.0f;
    if (input.a.pressed)
    {
        a_opacity = 0.4f;
    }

    vk.instance_data_wire[3].max = { player[web.local_id].pos_curr.x + 10.0f, player[web.local_id].pos_curr.y + 10.0f, 2.25f, 0.0f };
    vk.instance_data_wire[3].min = { player[web.local_id].pos_curr.x - 10.0f, player[web.local_id].pos_curr.y - 10.0f, 2.25f, 0.0f };
    vk.instance_data_wire[3].color = { 1.0f, 1.0f, 1.0f, a_opacity };
    vk.instance_data_wire[3].id = 1;

    if (player_states[web.local_id].status_flags & IS_Q_CHARGING)
    {
        player[web.local_id].q_spell.size += 2.00f * vk.physics_dt;
    }
    float q_auto = player[web.local_id].q_spell.size;

    player[web.local_id].q_spell.bb.min = { player[web.local_id].q_spell.pos.x - q_auto,  player[web.local_id].q_spell.pos.y - q_auto,  player[web.local_id].q_spell.pos.z + 2.0f };
    player[web.local_id].q_spell.bb.max = { player[web.local_id].q_spell.pos.x + q_auto,  player[web.local_id].q_spell.pos.y + q_auto,  player[web.local_id].q_spell.pos.z + 2.0f };

    vk.instance_data_wire[4].max = { player[web.local_id].q_spell.bb.max.x, player[web.local_id].q_spell.bb.max.y, player[web.local_id].q_spell.bb.max.z , 0.0f };
    vk.instance_data_wire[4].min = { player[web.local_id].q_spell.bb.min.x, player[web.local_id].q_spell.bb.min.y, player[web.local_id].q_spell.bb.min.z , 0.0f };
    vk.instance_data_wire[4].color = { 1.0f, 0.0f, 0.0f, 0.33f };
    vk.instance_data_wire[4].id = 0;

    if (player_states[web.enemy_id].status_flags & IS_Q_CHARGING)
    {
        player[web.enemy_id].q_spell.size += 2.00f * vk.physics_dt;
    }
    float qe_auto = player[web.enemy_id].q_spell.size;

    player[web.enemy_id].q_spell.bb.min = { player[web.enemy_id].q_spell.pos.x - qe_auto,  player[web.enemy_id].q_spell.pos.y - qe_auto,  player[web.enemy_id].q_spell.pos.z + 2.0f };
    player[web.enemy_id].q_spell.bb.max = { player[web.enemy_id].q_spell.pos.x + qe_auto,  player[web.enemy_id].q_spell.pos.y + qe_auto,  player[web.enemy_id].q_spell.pos.z + 2.0f };

    vk.instance_data_wire[5].max = { player[web.enemy_id].q_spell.bb.max.x, player[web.enemy_id].q_spell.bb.max.y, player[web.enemy_id].q_spell.bb.max.z , 0.0f };
    vk.instance_data_wire[5].min = { player[web.enemy_id].q_spell.bb.min.x, player[web.enemy_id].q_spell.bb.min.y, player[web.enemy_id].q_spell.bb.min.z , 0.0f };
    vk.instance_data_wire[5].color = { 1.0f, 0.0f, 0.0f, 0.33f };
    vk.instance_data_wire[5].id = 0;

    size_t bb_upload_size = sizeof(InstanceDataWire) * 6;
    wgpuQueueWriteBuffer(vk.queue, vk.instance_wire_buffer.buffer, 0, vk.instance_data_wire, bb_upload_size);
}
void UpdateCamPosition(double delta)
{
    float movement = cam.speed * (float)delta;

    if ((input.mouse_pos.x < 30) && (cam.pos.x > 5.0))
    {
        cam.pos.x -= movement;
        cam.look_at.x -= movement;
    }
    else if ((input.mouse_pos.x > win.extent_x - 30.0f) && (cam.pos.x < 45.0f))
    {
        cam.pos.x += movement;
        cam.look_at.x += movement;
    }
    if ((input.mouse_pos.y < 30) && (cam.pos.y < 30.0f))
    { 
        cam.pos.y += movement;
        cam.look_at.y += movement;
    }
    else if ((input.mouse_pos.y > win.extent_y - 30) && (cam.pos.y > -10.0f))
    {
        cam.pos.y -= movement;
        cam.look_at.y -= movement;
    }

    if (input.spacebar.ended_down)
    {
        cam.pos = { player[web.local_id].pos_curr.x, player[web.local_id].pos_curr.y - 15.0f, 35.0f };
        cam.look_at = { player[web.local_id].pos_curr.x, player[web.local_id].pos_curr.y + 1.0f, 1.0f };
    }

    input.ray.position = { cam.pos };
}
void UpdatePositions()
{
#ifndef __EMSCRIPTEN__
    player_states[web.local_id].x = player[web.local_id].pos_curr.x;
    player_states[web.local_id].y = player[web.local_id].pos_curr.y;
    if (player_states[web.local_id].status_flags & IS_MOVING)
    {
        if ((v2_distance({ player[web.local_id].pos_curr.x,   player[web.local_id].pos_curr.y },
            { player[web.local_id].dest.x,       player[web.local_id].dest.y }) > 0.1f))
        {
            player[web.local_id].movement.x = player[web.local_id].dest.x - player[web.local_id].pos_curr.x;
            player[web.local_id].movement.y = player[web.local_id].dest.y - player[web.local_id].pos_curr.y;
            player[web.local_id].movement = v3_normalize(player[web.local_id].movement);
            if (player_states[web.local_id].status_flags & IS_ROLLING)
            {
                player[web.local_id].movement *= 13.0f * vk.physics_dt;
            }
            else { player[web.local_id].movement *= player[web.local_id].speed; }
            player[web.local_id].pos_curr += player[web.local_id].movement;
        }
        else
        {
            player[web.local_id].moving = false;
            player_states[web.local_id].status_flags &= ~IS_MOVING;
        }

    }
#endif
    if (player_states[web.local_id].status_flags & IS_DEAD)
    {
        player[web.local_id].moving = false;
        player[web.local_id].targeting = false;
        player[web.local_id].pos_curr = player[web.local_id].origin;
        return;
    }
#ifdef __EMSCRIPTEN__
    float alpha = 1.0f - expf(-40.0f * vk.physics_dt);
    float target_x = player_states[web.local_id].x;
    float target_y = player_states[web.local_id].y;
    player[web.local_id].pos_curr.x += (target_x - player[web.local_id].pos_curr.x) * alpha;
    player[web.local_id].pos_curr.y += (target_y - player[web.local_id].pos_curr.y) * alpha;
#endif

    if (player_states[web.local_id].status_flags & IS_Q_FLYING)
    {
        player[web.local_id].q_spell.pos.x = player_states[web.local_id].qx;
        player[web.local_id].q_spell.pos.y = player_states[web.local_id].qy;
        player[web.local_id].q_spell.pos.z = player_states[web.local_id].qz;
    }

    if (player_states[web.local_id].status_flags & IS_CASTING)
    {
        if (player[web.local_id].current_anim_id != 3)
        {
            SetEntityAnimation(&player[web.local_id], 3, true);
        }
        player[web.local_id].movement.x = player[web.enemy_id].pos_curr.x - player[web.local_id].pos_curr.x;
        player[web.local_id].movement.y = player[web.enemy_id].pos_curr.y - player[web.local_id].pos_curr.y;

        player[web.local_id].angle = (atan2f(player[web.local_id].movement.y, player[web.local_id].movement.x) - 1.5708f);
        player[web.local_id].moving = false;
    }
    else if (player_states[web.local_id].status_flags & IS_MOVING)
    {
        player[web.local_id].movement.x = player[web.local_id].dest.x - player[web.local_id].pos_curr.x;
        player[web.local_id].movement.y = player[web.local_id].dest.y - player[web.local_id].pos_curr.y;

        player[web.local_id].angle = (atan2f(player[web.local_id].dest.y - player[web.local_id].pos_curr.y,
                                             player[web.local_id].dest.x - player[web.local_id].pos_curr.x) - 1.5708f);
        player[web.local_id].moving = true;
    }
    else
    {
        player[web.local_id].moving = false;
    }

    if (!player[web.local_id].autos.moving)
    {
        player[web.local_id].autos.position = player[web.local_id].pos_curr;
    }
    else
    {
        player[web.local_id].autos.destination = player[web.enemy_id].pos_curr;
        player[web.local_id].autos.movement.x = player[web.local_id].autos.destination.x - player[web.local_id].autos.position.x;
        player[web.local_id].autos.movement.y = player[web.local_id].autos.destination.y - player[web.local_id].autos.position.y;
        player[web.local_id].autos.movement = v3_normalize(player[web.local_id].autos.movement);
        player[web.local_id].autos.movement *= player[web.local_id].autos.speed;
        player[web.local_id].autos.position += player[web.local_id].autos.movement;

        if (v2_distance({ player[web.local_id].autos.position.x, player[web.local_id].autos.position.y },
            { player[web.enemy_id].pos_curr.x, player[web.enemy_id].pos_curr.y }) <= 1.0f)
        {
            player[web.local_id].autos.moving = false;
            player[web.local_id].autos.position = player[web.enemy_id].pos_curr;
        }
    }

    if (player_states[web.local_id].status_flags & IS_Q_CHARGING)
    {
        player[web.local_id].q_spell.pos = { player[web.local_id].pos_curr.x, player[web.local_id].pos_curr.y, player[web.local_id].pos_curr.z + 7.0f };
    }
    else if (player_states[web.local_id].status_flags & IS_Q_LANDED)
    {
        player[web.local_id].q_spell.timer += vk.frame_delta;
        if (player[web.local_id].q_spell.timer > 4.0f)
        {
            player[web.local_id].q_spell.timer = 0.0f;
            player[web.local_id].q_spell.size = 0.0f;
            player_states[web.local_id].status_flags &= ~IS_Q_LANDED;
        }
    }

    if (player[web.local_id].roll_cd > 0.0f)
    {
        player[web.local_id].roll_cd -= vk.frame_delta;
        if (player[web.local_id].roll_cd < 0.0f)
        {
            player[web.local_id].roll_cd = 0.0f;
        }
    }

    if (player[web.local_id].heal_cd > 0.0f)
    {
        player[web.local_id].heal_cd -= vk.frame_delta;
        if (player[web.local_id].heal_cd < 0.0f)
        {
            player[web.local_id].heal_cd = 0.0f;
        }
    }

    if (player[web.local_id].q_spell.cd > 0.0f)
    {
        player[web.local_id].q_spell.cd -= vk.frame_delta;
        if (player[web.local_id].q_spell.cd < 0.0f)
        {
            player[web.local_id].q_spell.cd = 0.0f;
        }
    }
}
void UpdateEnemy()
{
#ifdef __EMSCRIPTEN__
    if (player_states[web.enemy_id].status_flags & IS_DEAD)
    {
        player[web.enemy_id].moving = false;
        player[web.enemy_id].targeting = false;
        player[web.enemy_id].pos_curr = player[web.enemy_id].origin;
        return;
    }

    float alpha = 1.0f - expf(-40.0f * vk.physics_dt);
    float target_x = player_states[web.enemy_id].x;
    float target_y = player_states[web.enemy_id].y;
    player[web.enemy_id].pos_curr.x += (target_x - player[web.enemy_id].pos_curr.x) * alpha;
    player[web.enemy_id].pos_curr.y += (target_y - player[web.enemy_id].pos_curr.y) * alpha;

    if (player_states[web.enemy_id].status_flags & IS_Q_FLYING)
    {
        player[web.enemy_id].q_spell.pos.x = player_states[web.enemy_id].qx;
        player[web.enemy_id].q_spell.pos.y = player_states[web.enemy_id].qy;
        player[web.enemy_id].q_spell.pos.z = player_states[web.enemy_id].qz;
    }

    if (player_states[web.enemy_id].status_flags & IS_CASTING)
    {
        if (player[web.enemy_id].current_anim_id != 3)
        {
            SetEntityAnimation(&player[web.enemy_id], 3, true);
        }
        player[web.enemy_id].movement.x = player[web.local_id].pos_curr.x - player[web.enemy_id].pos_curr.x;
        player[web.enemy_id].movement.y = player[web.local_id].pos_curr.y - player[web.enemy_id].pos_curr.y;

        player[web.enemy_id].angle = (atan2f(player[web.enemy_id].movement.y, player[web.enemy_id].movement.x)) - 1.5708f;
        player[web.enemy_id].moving = false;
    }
    else if (player_states[web.enemy_id].status_flags & IS_MOVING)
    {
        player[web.enemy_id].movement.x = player_states[web.enemy_id].dx - player[web.enemy_id].pos_curr.x;
        player[web.enemy_id].movement.y = player_states[web.enemy_id].dy - player[web.enemy_id].pos_curr.y;

        player[web.enemy_id].angle = (atan2f(player_states[web.enemy_id].dy - player[web.enemy_id].pos_curr.y,
                                             player_states[web.enemy_id].dx - player[web.enemy_id].pos_curr.x)) - 1.5708f;
        player[web.enemy_id].moving = true;
    }
    else
    {
        player[web.enemy_id].moving = false;
    }

    if (!player[web.enemy_id].autos.moving)
    {
        player[web.enemy_id].autos.position = player[web.enemy_id].pos_curr;
    }
    else
    {
        player[web.enemy_id].autos.destination = player[web.local_id].pos_curr;
        player[web.enemy_id].autos.movement.x = player[web.enemy_id].autos.destination.x - player[web.enemy_id].autos.position.x;
        player[web.enemy_id].autos.movement.y = player[web.enemy_id].autos.destination.y - player[web.enemy_id].autos.position.y;
        player[web.enemy_id].autos.movement = v3_normalize(player[web.enemy_id].autos.movement);
        player[web.enemy_id].autos.movement *= player[web.enemy_id].autos.speed;
        player[web.enemy_id].autos.position += player[web.enemy_id].autos.movement;

        if (v2_distance({ player[web.enemy_id].autos.position.x, player[web.enemy_id].autos.position.y },
            { player[web.local_id].pos_curr.x, player[web.local_id].pos_curr.y }) <= 1.0f)
        {
            player[web.enemy_id].autos.moving = false;
            player[web.enemy_id].autos.position = player[web.local_id].pos_curr;
        }
    }

    if (player_states[web.enemy_id].status_flags & IS_Q_CHARGING)
    {
        player[web.enemy_id].q_spell.pos = { player[web.enemy_id].pos_curr.x, player[web.enemy_id].pos_curr.y, player[web.enemy_id].pos_curr.z + 7.0f };
    }
    else if (player_states[web.enemy_id].status_flags & IS_Q_LANDED)
    {
        if (player[web.enemy_id].q_spell.pos.z <= 0)
        {
            player[web.enemy_id].q_spell.pos.z = 0.1f;
        }

        player[web.enemy_id].q_spell.timer += vk.frame_delta;
        if (player[web.enemy_id].q_spell.timer > 4.0f)
        {
            player[web.enemy_id].q_spell.timer = 0.0f;
            player[web.enemy_id].q_spell.size = 0.0f;
        }
    }
#endif 
}
void EvaluateAnimations(float delta)
{
    uint32_t local_anim = 1;
    player[web.local_id].anim_speed = 1.0f;

    if (player_states[web.local_id].status_flags & IS_ROLLING)
    {
        local_anim = 2;
        player[web.local_id].anim_speed = 2.8f;
    }
    else if (player_states[web.local_id].status_flags & IS_HEALING)
    {
        local_anim = 7;
    }
    else if (player_states[web.local_id].status_flags & IS_Q_FLYING)
    {
        local_anim = 5;
    }
    else if (player_states[web.local_id].status_flags & IS_CASTING)
    {
        local_anim = 3;
    }
    else if (player_states[web.local_id].status_flags & IS_MOVING)
    {
        local_anim = 4;
    }
    SetEntityAnimation(&player[web.local_id], local_anim, true);

    uint32_t enemy_anim = 1;
    player[web.enemy_id].anim_speed = 1.0f;

    if (player_states[web.enemy_id].status_flags & IS_ROLLING)
    {
        enemy_anim = 2;
        player[web.enemy_id].anim_speed = 2.8f;
    }
    else if (player_states[web.enemy_id].status_flags & IS_HEALING)
    {
        enemy_anim = 7;
    }
    else if (player_states[web.enemy_id].status_flags & IS_CASTING)
    {
        enemy_anim = 3;
    }
    else if (player_states[web.enemy_id].status_flags & IS_MOVING)
    {
        enemy_anim = 4;
    }

    SetEntityAnimation(&player[web.enemy_id], enemy_anim, true);

    UpdateEntityAnimation(&player[web.local_id], delta);
    UpdateEntityAnimation(&player[web.enemy_id], delta);

    CheckAnimationEvents(&player[web.local_id], delta);
    CheckAnimationEvents(&player[web.enemy_id], delta);
}
void CheckMouseHover()
{
    static uint32_t current_cursor_state = 0;
    uint32_t new_cursor_state = 0;

    input.ray.direction = RayCast(input.mouse_pos.x, input.mouse_pos.y,
                                  cam.view, cam.proj, (float)win.extent_x, (float)win.extent_y);
    input.collision = GetRayCollisionBox(input.ray, player[web.enemy_id].bb);
    if (!input.collision.hit)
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
            SetCursor("cursor.png");
        }
        else if (current_cursor_state == 1)
        {
            SetCursor("cursor_red.png");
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

    if ((vk.num_boxes > 0) || (vk.num_circles > 0))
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

void InitWorld()
{
    cam.model = mat4_diagonal(1.0f);
    cam.proj = mat4_perspective(DegToRad(40.0f), (float)win.extent_x / (float)win.extent_y, 1.0f);
    cam.speed = 80.0f;
    world_box.min = { 2.5f, 2.5f, 0.0f };
    world_box.max = { 47.5f, 47.5f, 0.0f };

    player[web.local_id] = {};
    player[web.enemy_id] = {};

    if (web.local_id == 0)
    {
        player[web.local_id].pos_curr = { 15.0f, 15.0f, 0.0f };
        player[web.enemy_id].pos_curr = { 35.0f, 35.0f, 0.0f };
        player[web.local_id].origin = { 15.0f, 15.0f, 0.0f };
        player[web.enemy_id].origin = { 35.0f, 35.0f, 0.0f };
    }
    else
    {
        player[web.local_id].pos_curr = { 35.0f, 35.0f, 0.0f };
        player[web.enemy_id].pos_curr = { 15.0f, 15.0f, 0.0f };
        player[web.local_id].origin = { 35.0f, 35.0f, 0.0f };
        player[web.enemy_id].origin = { 15.0f, 15.0f, 0.0f };
    }

    cam.pos = { 25.0f, 10.0f, 35.0f };
    cam.look_at = { 25.0f, 26.0f, 1.0f };

    player[web.local_id].speed = 5.0f * vk.physics_dt;
    player[web.local_id].moving = false;
    player[web.local_id].model_mesh = &vk.model_meshes[1];
    player[web.local_id].instance_data.bone_offset = 0;
    player[web.local_id].current_anim_id = 1;
    player[web.local_id].autos = {};
    player[web.local_id].autos.position = player[web.local_id].pos_curr;;
    player[web.local_id].autos.speed = 30.0f * vk.physics_dt;

    player[web.enemy_id].speed = 5.0f * vk.physics_dt;
    player[web.enemy_id].moving = false;
    player[web.enemy_id].model_mesh = &vk.model_meshes[1];
    player[web.enemy_id].instance_data.bone_offset = 66;
    player[web.enemy_id].current_anim_id = 1;
    player[web.enemy_id].autos = {};
    player[web.enemy_id].autos.position = player[web.enemy_id].pos_curr;
    player[web.enemy_id].autos.speed = 30.0f * vk.physics_dt;

    player[web.local_id].q_spell = {};
    player[web.local_id].q_spell.pos = { player[web.local_id].pos_curr.x, player[web.local_id].pos_curr.y, player[web.local_id].pos_curr.z + 7.0f };
    player[web.local_id].q_spell.speed = 150.0f * vk.physics_dt;
    player[web.local_id].q_spell.size = 0.0f;
    player[web.local_id].q_spell.timer = 0.0f;

    player[web.enemy_id].q_spell = {};
    player[web.enemy_id].q_spell.pos = { player[web.enemy_id].pos_curr.x, player[web.enemy_id].pos_curr.y, player[web.enemy_id].pos_curr.z + 7.0f };
    player[web.enemy_id].q_spell.speed = 150.0f * vk.physics_dt;
    player[web.enemy_id].q_spell.size = 0.0f;
    player[web.enemy_id].q_spell.timer = 0.0f;

    gubo = {};
    gubo.window = { (float)win.extent_x, (float)win.extent_y };

    input.mouse_pos.x = win.x / 2.0f;
    input.mouse_pos.y = win.y / 2.0f;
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
    SetCursor("cursor.png");
#else
    web.local_id = 0;
    web.enemy_id = 1;
#endif
}

void UpdateGame(float delta)
{
    static bool cam_init = false;
    if (!cam_init)
    {
        if (web.local_id == 0)
        {
            cam.pos = { 15.0f, 0.0f, 35.0f };
            cam.look_at = { 15.0f, 16.0f, 1.0f };
        }
        else
        {
            cam.pos = { 35.0f, 20.0f, 35.0f };
            cam.look_at = { 35.0f, 36.0f, 1.0f };
        }
        cam_init = true;
    }
    vk.accumulator += delta;

    while (vk.accumulator >= vk.physics_dt)
    {
        UpdatePositions();
        UpdateEnemy();
        vk.accumulator -= vk.physics_dt;
    }
    CheckMouseHover();
    EvaluateAnimations(delta);

    CalculateBones(&player[web.local_id]);
    CalculateBones(&player[web.enemy_id]);
    UploadBonesGPU(&player[web.local_id]);
    UploadBonesGPU(&player[web.enemy_id]);

    web.since_last_packet += delta;
    UploadGPU();

    UpdateCamPosition(delta);
    Render();

    double work_end = glfwGetTime();
    double true_cpu_ms = (work_end - vk.last_time) * 1000.0;

    static double print_timer = 0.0;
    print_timer += delta;
    if (print_timer >= 5.0)
    {
        double current_fps = 1000.0 / true_cpu_ms;
        printf("%.2f cpu ms | %.1f FPS\n", true_cpu_ms, current_fps);
        print_timer -= 5.0;
    }
}
