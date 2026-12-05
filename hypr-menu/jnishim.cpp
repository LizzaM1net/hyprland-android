// SPDX-License-Identifier: Apache-2.0
//
// jnishim.cpp — запуск Qt для Android без Java VM.
//
// Бинарный Qt для Android рассчитан на то, что его загрузила JVM, и в ряде мест вызывает JNI
// без проверок (QCoreApplicationPrivate::appVersion, QLibraryPrivate::load_sys → androidSdkVersion,
// QStandardPaths...). Поэтому подставляем «пустую» Java:
//   * JavaVM::GetEnv/AttachCurrentThread выдают фиктивную JNIEnv и JNI_OK;
//   * все функции фиктивной JNIEnv — пустышки, возвращающие 0 (нет исключений, все объекты/классы
//     получаются «невалидными», и Qt идёт по своим обычным веткам «Java-объект недоступен»).
#include "jnishim.h"

#include <dlfcn.h>
#include <jni.h>

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>

// ---- раскладки из jni.h (в режиме C++ это классы _JNIEnv/_JavaVM; повторяем их по памяти)
struct FakeJNIEnv {
    const void *functions; // как _JNIEnv: первое поле — указатель на JNINativeInterface
};
struct FakeJNIInvokeInterface {
    void *reserved0;
    void *reserved1;
    void *reserved2;
    jint (JNICALL *DestroyJavaVM)(JavaVM *vm);
    jint (JNICALL *AttachCurrentThread)(JavaVM *vm, JNIEnv **penv, void *args);
    jint (JNICALL *DetachCurrentThread)(JavaVM *vm);
    jint (JNICALL *GetEnv)(JavaVM *vm, void **penv, jint version);
    jint (JNICALL *AttachCurrentThreadAsDaemon)(JavaVM *vm, JNIEnv **penv, void *args);
};
struct FakeJavaVM {
    const FakeJNIInvokeInterface *functions; // как _JavaVM
};

static FakeJNIEnv g_fakeEnv = { nullptr };
static FakeJavaVM g_fakeVm = { nullptr };

// Универсальная пустышка: ничего не делает, возвращает 0 (подходит для любой сигнатуры JNIEnv-функции).
extern "C" intptr_t fakeJniStub(intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
{
    return 0;
}

static jint JNICALL fakeDestroyJavaVM(JavaVM *) { return JNI_ERR; }
static jint JNICALL fakeAttachCurrentThread(JavaVM *, JNIEnv **penv, void *)
{
    if (penv)
        *penv = reinterpret_cast<JNIEnv *>(&g_fakeEnv);
    return JNI_OK;
}
static jint JNICALL fakeDetachCurrentThread(JavaVM *) { return JNI_OK; }
static jint JNICALL fakeGetEnv(JavaVM *, void **penv, jint)
{
    if (penv)
        *penv = &g_fakeEnv;
    return JNI_OK;
}
static jint JNICALL fakeAttachCurrentThreadAsDaemon(JavaVM *, JNIEnv **penv, void *)
{
    if (penv)
        *penv = reinterpret_cast<JNIEnv *>(&g_fakeEnv);
    return JNI_OK;
}
// GetJavaVM(JNIEnv*, JavaVM**) записывает указатель на VM — единственная JNIEnv-функция,
// чей выходной параметр Qt может использовать без проверки.
static jint JNICALL fakeGetJavaVM(JNIEnv *, JavaVM **vm)
{
    if (vm)
        *vm = reinterpret_cast<JavaVM *>(&g_fakeVm);
    return JNI_OK;
}

static const FakeJNIInvokeInterface g_fakeInvoke = {
    nullptr, nullptr, nullptr, fakeDestroyJavaVM, fakeAttachCurrentThread, fakeDetachCurrentThread, fakeGetEnv,
    fakeAttachCurrentThreadAsDaemon,
};

// Адрес файл-статической переменной g_javaVM в libQt6Core: декодируем тело
//   QtAndroidPrivate::javaVM():  adrp x8, g_javaVM@PAGE ; ldr x0, [x8, g_javaVM@PAGEOFF] ; ret
static JavaVM **findQtJavaVMSlot(std::string *error)
{
    using getter_t = JavaVM *(*)(void);
    void *sym = dlsym(RTLD_DEFAULT, "_ZN16QtAndroidPrivate6javaVMEv"); // QtAndroidPrivate::javaVM()
    if (!sym) {
        *error = "QtAndroidPrivate::javaVM() not found (is libQt6Core loaded?)";
        return nullptr;
    }
    const uint32_t *code = reinterpret_cast<const uint32_t *>(sym);
    // может стоять landing pad BTI/PAC (NDK собирает с -mbranch-protection): пропускаем одну инструкцию-hint
    if ((code[0] & 0xffffff00u) == 0xd5032400u /* bti */ || (code[0] & 0xfffffc1fu) == 0xd503231fu /* paciasp/pacibsp */)
        code += 1;
    const uint32_t adrp = code[0];
    const uint32_t ldr = code[1];
    if ((adrp & 0x9f000000u) != 0x90000000u || (ldr & 0xffc00000u) != 0xf9400000u ||
        (code[2] & 0xfffffc1fu) != 0xd65f0000u) {
        *error = "unexpected QtAndroidPrivate::javaVM() prologue (not adrp/ldr/ret)";
        return nullptr;
    }
    const int64_t immlo = (adrp >> 29) & 3;
    const int64_t immhi = (adrp >> 5) & 0x7ffff;
    int64_t imm = (immhi << 2) | immlo;
    imm = (imm << 43) >> 43; // знаковое расширение 21 бита
    const uint64_t page = (reinterpret_cast<uint64_t>(code) & ~0xfffull) + (static_cast<uint64_t>(imm) << 12);
    const uint32_t rd = adrp & 31, rn = (ldr >> 5) & 31, rt = ldr & 31;
    if (rd != rn || rt != 0) {
        *error = "unexpected register use in QtAndroidPrivate::javaVM()";
        return nullptr;
    }
    const uint64_t offset = static_cast<uint64_t>((ldr >> 10) & 0xfff) << 3;
    return reinterpret_cast<JavaVM **>(page + offset);
}

bool installFakeJavaVM(QString *error)
{
    // таблица JNIEnv: все функции — пустышки, кроме GetJavaVM
    static void *envTable[sizeof(struct JNINativeInterface) / sizeof(void *) + 8];
    const size_t count = sizeof(struct JNINativeInterface) / sizeof(void *);
    for (size_t i = 0; i < count + 8; i++)
        envTable[i] = reinterpret_cast<void *>(&fakeJniStub);
    envTable[offsetof(struct JNINativeInterface, GetJavaVM) / sizeof(void *)] = reinterpret_cast<void *>(&fakeGetJavaVM);
    g_fakeEnv.functions = envTable;
    g_fakeVm.functions = &g_fakeInvoke;

    std::string err;
    JavaVM **slot = findQtJavaVMSlot(&err);
    if (!slot) {
        if (error)
            *error = QString::fromStdString(err);
        return false;
    }
    *slot = reinterpret_cast<JavaVM *>(&g_fakeVm);
    return true;
}
