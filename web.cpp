#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <iostream>
#include "include/renderer.h"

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

EM_JS(void, JS_ShowLobbyLink, (const char* code_ptr),
    {
        const code = UTF8ToString(code_ptr);

        document.getElementById("menu-container").style.display = "none";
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
        document.getElementById("menu-container").style.display = "none";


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

        console.error("Message: ", message);

        const connectingSec = document.getElementById("connecting-section");
        const statusText = document.getElementById("connecting-status");
        const genSec = document.getElementById("1v1-section");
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
        web.host_id = local_id;

        if (local_id == 0)
        {
            web.guest_id = 1;
        }
        else
        {
            web.guest_id = 0;
        }
    }

    EMSCRIPTEN_KEEPALIVE
        void StartLobby()
    {
        gc.paused = false;
    }

    EMSCRIPTEN_KEEPALIVE
        void SetServerID(char server_char)
    {
        web.server_id = server_char;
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

        for (int i = 0; i < gc.active_autos; i++)
        {
            web.pos_prev_aattack[i] = gc.auto_attacks[i].pos;
        }

        memcpy(gc.auto_attacks, header.aattacks_server, sizeof(gc.auto_attacks));
        gc.active_autos = header.aattacks_count;

        for (int i = 0; i < header.player_count; i++)
        {
            if (offset + sizeof(ServerPlayerState) > len) break;

            ServerPlayerState player_state;
            std::memcpy(&player_state, data + offset, sizeof(ServerPlayerState));
            offset += sizeof(ServerPlayerState);

            gc.player_server[player_state.player_id].x = player_state.x;
            gc.player_server[player_state.player_id].y = player_state.y;
            gc.player_server[player_state.player_id].dx = player_state.dx;
            gc.player_server[player_state.player_id].dy = player_state.dy;
            gc.player_server[player_state.player_id].qx = player_state.qx;
            gc.player_server[player_state.player_id].qy = player_state.qy;
            gc.player_server[player_state.player_id].qz = player_state.qz;
            gc.player_server[player_state.player_id].hp = player_state.hp;
            gc.player_server[player_state.player_id].status_flags = player_state.status_flags;
            // g_client_players[player_state.player_id].last_server_tick = header.server_tick;
        }
    }

    EMSCRIPTEN_KEEPALIVE
        void FocusCanvas()
    {
        emscripten_run_script("document.getElementById('canvas').focus();");
    }

    EMSCRIPTEN_KEEPALIVE
        void SetWebCursor(const char* path)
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
                    console.error("SetWebCursor: could not find HTML canvas element\n");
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
            JS_PresentError("Waiting for your opponent to join. Send this link to your opponent.", yellow);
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
            JS_PresentError("Lobby closed. Ctrl + R to reload.", yellow);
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
        //globalThis.pkerSocket = new WebSocket("ws://127.0.0.1:8080", "tcp-protocol");
        if (globalThis.server_id == 0)
        {
            globalThis.pkerSocket = new WebSocket("wss://game.pker.io:8443", "tcp-protocol");
        }
        else
        {
            globalThis.pkerSocket = new WebSocket("wss://na1.pker.io:8443", "tcp-protocol");
        }
        globalThis.pkerSocket.binaryType = "arraybuffer";

        const urlParams = new URLSearchParams(window.location.search);
        const targetCode = urlParams.get('code');

        if (!targetCode)
        {
            _SetLocalID(0);
        }
        else
        {
            _SetLocalID(1);
        }

        globalThis.pkerSocket.onopen = () =>
        {
            console.log("Connected to OCI server!");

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
            const genSec = document.getElementById("1v1-section");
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
EM_JS(void, JS_ShowButtons, (),
    {
        const urlParams = new URLSearchParams(window.location.search);
        const targetCode = urlParams.get('code');

        document.getElementById("connecting-section").style.display = "none";

        if (!targetCode)
        {
            document.getElementById("menu-container").style.display = "flex";
        }
        else
        {

            const encoder = new TextEncoder();
            const codeBytes = encoder.encode(targetCode);

            if (globalThis.pkerSocket && globalThis.pkerSocket.readyState == WebSocket.OPEN)
            {
                const FIND_LOBBY = 12;
                const packet = new Uint8Array(1 + codeBytes.length);
                packet[0] = FIND_LOBBY;
                packet.set(codeBytes, 1);

                globalThis.pkerSocket.send(packet);
                window.history.replaceState({}, document.title, window.location.pathname);
            }
        }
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
        else
        {
            console.error("[ERROR] input_buffer dropped.\n");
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
        const whole_url = new URLSearchParams(window.location.search);
        const code = whole_url.get("code");
        document.getElementById("lobby-ui").style.display = "block";

        if (code == null)
        {
            const eu_button = document.getElementById("eu_btn");
            const na_button = document.getElementById("na_btn");
            document.getElementById("server-container").style.display = "flex";

            if (eu_button)
            {
                eu_button.onclick = () =>
                {
                    document.getElementById("server-container").style.display = "none";
                    document.getElementById("connecting-section").style.display = "block";

                    globalThis.server_id = 0;
                    _SetServerID('0');
                    //eu_button.disabled = true;
                };
            }
            if (na_button)
            {
                na_button.onclick = () =>
                {
                    document.getElementById("server-container").style.display = "none";
                    document.getElementById("connecting-section").style.display = "block";

                    globalThis.server_id = 1;
                    _SetServerID('1');
                    //na_button.disabled = true;
                };
            }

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
            const onev1btn = document.getElementById("1v1-btn");
            if (onev1btn)
            {
                onev1btn.onclick = () =>
                {
                    document.getElementById("menu-container").style.display = "none";

                    if (globalThis.pkerSocket && globalThis.pkerSocket.readyState == WebSocket.OPEN)
                    {
                        const CREATE_CLIENT = 11;
                        const packet = new Uint8Array([CREATE_CLIENT]);
                        globalThis.pkerSocket.send(packet);
                    }
                };
            }
        }
        else
        {
            document.getElementById("server-container").style.display = "none";
            document.getElementById("connecting-section").style.display = "block";

            if (code && code.length > 0) 
            {
                const id = code.charAt(0); 
                if (id == "0")
                {
                    _SetServerID('0');
                    globalThis.server_id = 0;
                }
                else
                {
                    _SetServerID('1');
                    globalThis.server_id = 1;
                }
            }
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