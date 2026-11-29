#include "titan_native_methods.h"

/* Compile-time ABI checks for the key Titan lifecycle and input entrypoints. */
void titan_jni_abi_probe(void) {
    TitanJString (*create_game_main)(
        TitanJNIEnv *, TitanJClass, TitanJObject, TitanJString, TitanJString,
        TitanJString, TitanJLong, TitanJInt, TitanJInt, TitanJInt, TitanJInt
    ) = Java_com_supercell_titan_GameApp_createGameMain;
    TitanJBoolean (*init_game)(
        TitanJNIEnv *, TitanJClass, TitanJInt, TitanJInt, TitanJString
    ) = Java_com_supercell_titan_GameApp_init;
    void (*set_touch)(
        TitanJNIEnv *, TitanJClass, TitanJInt, TitanJInt, TitanJInt, TitanJInt
    ) = Java_com_supercell_titan_GameApp_setTouch;
    TitanJBoolean (*update_game)(TitanJNIEnv *, TitanJClass) =
        Java_com_supercell_titan_GameApp_update;
    void (*stop_game)(TitanJNIEnv *, TitanJClass) =
        Java_com_supercell_titan_GameApp_stop;
    TitanJInt (*fmod_read_at)(
        TitanJNIEnv *, TitanJClass, TitanJLong, TitanJLong, TitanJByteArray,
        TitanJInt, TitanJInt
    ) = Java_org_fmod_MediaCodec_fmodReadAt;

    (void)create_game_main;
    (void)init_game;
    (void)set_touch;
    (void)update_game;
    (void)stop_game;
    (void)fmod_read_at;
}

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]