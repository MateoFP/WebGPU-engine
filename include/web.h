#pragma once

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
    void JS_ShowButtons();

    void FocusCanvas();
    void SetWebCursor(const char* path);
    void OnEstablishedConnection();
    void OnLostConnection();
    void OnReceiveServerPacket(uint8_t* data, size_t byte_length);
    void StartLobby();
    void ProcessServerState(uint8_t* data, size_t len);
    void SetLocalID(uint8_t local_id);
    void SetServerID(char server_id);
}