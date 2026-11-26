#pragma once
#include <jni.h>
namespace onyx::accounts {
void init(JNIEnv* env, jclass io, jclass session);
void pump(JNIEnv* env, bool home);
void resume();
void stop(JNIEnv* env);
}
