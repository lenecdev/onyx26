#pragma once
#include <jni.h>
namespace onyx::minecraft {

void install(JavaVM* vm, JNIEnv* env);

void stop(JNIEnv* env);



void uninstall(JNIEnv* env);
}
