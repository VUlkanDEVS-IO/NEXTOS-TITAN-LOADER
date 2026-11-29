#ifndef TITAN_NATIVE_METHODS_H
#define TITAN_NATIVE_METHODS_H

/*
 * ABI declarations generated from the native-method table in
 * royaleoffline-beta3.apk (classes.dex, ARM32 armeabi-v7a).
 *
 * These are declarations only. They do not implement a JVM, JNI function
 * table, Android objects, class loader, callbacks, or activity lifecycle.
 */
#include <stdint.h>

typedef uint8_t  TitanJBoolean;
typedef int32_t  TitanJInt;
typedef int64_t  TitanJLong;
typedef float    TitanJFloat;
typedef double   TitanJDouble;

typedef struct TitanJObjectRef *TitanJObject;
typedef TitanJObject TitanJClass;
typedef TitanJObject TitanJString;
typedef TitanJObject TitanJByteArray;

/* JNI C ABI: env/vm are pointers to the corresponding interface pointer. */
typedef const struct TitanJNINativeInterface *TitanJNIEnv;
typedef const struct TitanJNIInvokeInterface *TitanJavaVM;

typedef TitanJInt (*TitanJNIOnLoadFn)(TitanJavaVM *vm, void *reserved);

#ifdef __cplusplus
extern "C" {
#endif

/* com.supercell.titan.GameApp */
TitanJBoolean Java_com_supercell_titan_GameApp_backButtonPressed(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_clearTouches(TitanJNIEnv *env, TitanJClass clazz);
TitanJString Java_com_supercell_titan_GameApp_createGameMain(TitanJNIEnv *env, TitanJClass clazz, TitanJObject asset_manager, TitanJString arg1, TitanJString arg2, TitanJString arg3, TitanJLong arg4, TitanJInt arg5, TitanJInt arg6, TitanJInt arg7, TitanJInt arg8);
void Java_com_supercell_titan_GameApp_deinit(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_dialogDismissed(TitanJNIEnv *env, TitanJClass clazz, TitanJInt arg1, TitanJInt arg2);
TitanJInt Java_com_supercell_titan_GameApp_getAllowedScreenRotations(TitanJNIEnv *env, TitanJClass clazz);
TitanJInt Java_com_supercell_titan_GameApp_getDepthBits(TitanJNIEnv *env, TitanJClass clazz);
TitanJString Java_com_supercell_titan_GameApp_getFontPath(TitanJNIEnv *env, TitanJClass clazz, TitanJString path);
TitanJInt Java_com_supercell_titan_GameApp_getStencilBits(TitanJNIEnv *env, TitanJClass clazz);
TitanJInt Java_com_supercell_titan_GameApp_getSurfaceFormat(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_handleDeeplinkURL(TitanJNIEnv *env, TitanJClass clazz, TitanJString url);
TitanJBoolean Java_com_supercell_titan_GameApp_init(TitanJNIEnv *env, TitanJClass clazz, TitanJInt width, TitanJInt height, TitanJString config);
void Java_com_supercell_titan_GameApp_inputKeyboardDismissed(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_inputOkPressed(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_inputSelectionChanged(TitanJNIEnv *env, TitanJClass clazz, TitanJInt start, TitanJInt end);
void Java_com_supercell_titan_GameApp_inputTextChanged(TitanJNIEnv *env, TitanJClass clazz, TitanJString text);
void Java_com_supercell_titan_GameApp_keyboardSizeChanged(TitanJNIEnv *env, TitanJClass clazz, TitanJFloat width, TitanJFloat height);
void Java_com_supercell_titan_GameApp_logDebuggerException(TitanJNIEnv *env, TitanJClass clazz, TitanJString message);
void Java_com_supercell_titan_GameApp_setPushNotificationValues(TitanJNIEnv *env, TitanJClass clazz, TitanJInt count, TitanJString key, TitanJString value);
void Java_com_supercell_titan_GameApp_setTencentDiffLogin(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_setTencentLaunchParameter(TitanJNIEnv *env, TitanJClass clazz, TitanJString parameter, TitanJInt mode, TitanJString value);
void Java_com_supercell_titan_GameApp_setTencentLoggedOut(TitanJNIEnv *env, TitanJClass clazz, TitanJInt result);
void Java_com_supercell_titan_GameApp_setTencentLogin(TitanJNIEnv *env, TitanJClass clazz, TitanJString user, TitanJString token, TitanJInt result);
void Java_com_supercell_titan_GameApp_setTencentShareResult(TitanJNIEnv *env, TitanJClass clazz, TitanJInt result);
void Java_com_supercell_titan_GameApp_setTencentUserInfo(TitanJNIEnv *env, TitanJClass clazz, TitanJString info);
void Java_com_supercell_titan_GameApp_setTencentWaiting(TitanJNIEnv *env, TitanJClass clazz, TitanJBoolean waiting);
/* Dex signature confirmed: setTouch(IIII)V. Parameter meanings are not inferred here. */
void Java_com_supercell_titan_GameApp_setTouch(TitanJNIEnv *env, TitanJClass clazz, TitanJInt arg1, TitanJInt arg2, TitanJInt arg3, TitanJInt arg4);
void Java_com_supercell_titan_GameApp_soundSystemStart(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_soundSystemStop(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GameApp_start(TitanJNIEnv *env, TitanJClass clazz, TitanJString argument);
void Java_com_supercell_titan_GameApp_stop(TitanJNIEnv *env, TitanJClass clazz);
TitanJBoolean Java_com_supercell_titan_GameApp_update(TitanJNIEnv *env, TitanJClass clazz);

/* com.supercell.titan.GoogleServiceClient */
void Java_com_supercell_titan_GoogleServiceClient_onSignIn(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GoogleServiceClient_onSignInCanceled(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GoogleServiceClient_onSignInFailed(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GoogleServiceClient_onSignOut(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_GoogleServiceClient_updateNativeInstance(TitanJNIEnv *env, TitanJClass clazz, TitanJObject instance);

/* com.supercell.titan.LocationService */
void Java_com_supercell_titan_LocationService_locationChanged(TitanJNIEnv *env, TitanJClass clazz, TitanJLong timestamp, TitanJDouble latitude, TitanJDouble longitude);

/* com.supercell.titan.NativeFacebookManager */
void Java_com_supercell_titan_NativeFacebookManager_facebookFriends(TitanJNIEnv *env, TitanJClass clazz, TitanJString friends);
void Java_com_supercell_titan_NativeFacebookManager_facebookLinkStatistics(TitanJNIEnv *env, TitanJClass clazz, TitanJBoolean success, TitanJInt count, TitanJString data);
void Java_com_supercell_titan_NativeFacebookManager_facebookLogged(TitanJNIEnv *env, TitanJClass clazz, TitanJString user, TitanJString token);
void Java_com_supercell_titan_NativeFacebookManager_facebookLoginFailedWithError(TitanJNIEnv *env, TitanJClass clazz, TitanJString error, TitanJString detail);
void Java_com_supercell_titan_NativeFacebookManager_facebookLogout(TitanJNIEnv *env, TitanJClass clazz);
void Java_com_supercell_titan_NativeFacebookManager_facebookReceivedAppRequest(TitanJNIEnv *env, TitanJClass clazz, TitanJString request);
void Java_com_supercell_titan_NativeFacebookManager_facebookSentAppRequest(TitanJNIEnv *env, TitanJClass clazz, TitanJString request, TitanJString recipient);
void Java_com_supercell_titan_NativeFacebookManager_facebookUserInfo(TitanJNIEnv *env, TitanJClass clazz, TitanJString info);

/* com.supercell.titan.NativeHTTPClientManager */
void Java_com_supercell_titan_NativeHTTPClientManager_getFinished(TitanJNIEnv *env, TitanJClass clazz, TitanJBoolean success, TitanJInt request_id, TitanJByteArray response, TitanJInt status);
void Java_com_supercell_titan_NativeHTTPClientManager_postFinished(TitanJNIEnv *env, TitanJClass clazz, TitanJBoolean success, TitanJInt request_id, TitanJByteArray response, TitanJInt status);

/* com.supercell.titan.PurchaseManager */
void Java_com_supercell_titan_PurchaseManager_billingKunlunPurchaseWindowClosed(TitanJNIEnv *env, TitanJClass clazz, TitanJString product, TitanJString receipt, TitanJInt result);
void Java_com_supercell_titan_PurchaseManager_billingProductBought(TitanJNIEnv *env, TitanJClass clazz, TitanJString product, TitanJString order, TitanJString receipt, TitanJString signature, TitanJString payload, TitanJBoolean restored);
void Java_com_supercell_titan_PurchaseManager_billingProductCanceled(TitanJNIEnv *env, TitanJClass clazz, TitanJString product);
void Java_com_supercell_titan_PurchaseManager_billingProductFailed(TitanJNIEnv *env, TitanJClass clazz, TitanJString product, TitanJString reason, TitanJInt code);
void Java_com_supercell_titan_PurchaseManager_billingSetMarketplace(TitanJNIEnv *env, TitanJClass clazz, TitanJString marketplace);
void Java_com_supercell_titan_PurchaseManager_sendPurchasingEvent(TitanJNIEnv *env, TitanJClass clazz, TitanJString event);
void Java_com_supercell_titan_PurchaseManager_updateBillingProductDetails(TitanJNIEnv *env, TitanJClass clazz, TitanJString product, TitanJString details, TitanJInt result);

/* com.supercell.titan.TitanWebView */
void Java_com_supercell_titan_TitanWebView_onPageFinished(TitanJNIEnv *env, TitanJClass clazz, TitanJString url);
void Java_com_supercell_titan_TitanWebView_onPageStarted(TitanJNIEnv *env, TitanJClass clazz, TitanJString url);
void Java_com_supercell_titan_TitanWebView_onReceivedError(TitanJNIEnv *env, TitanJClass clazz, TitanJString error);
void Java_com_supercell_titan_TitanWebView_onSwipeRight(TitanJNIEnv *env, TitanJClass clazz);
TitanJBoolean Java_com_supercell_titan_TitanWebView_shouldOverrideUrlLoading(TitanJNIEnv *env, TitanJClass clazz, TitanJString url);

/* org.fmod.MediaCodec */
TitanJLong Java_org_fmod_MediaCodec_fmodGetSize(TitanJNIEnv *env, TitanJClass clazz, TitanJLong handle);
TitanJInt Java_org_fmod_MediaCodec_fmodReadAt(TitanJNIEnv *env, TitanJClass clazz, TitanJLong handle, TitanJLong offset, TitanJByteArray buffer, TitanJInt buffer_offset, TitanJInt count);

#ifdef __cplusplus
}
#endif

#endif /* TITAN_NATIVE_METHODS_H */

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]