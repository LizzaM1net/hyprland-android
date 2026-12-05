// SPDX-License-Identifier: Apache-2.0
//
// jnishim.h — запуск Qt для Android без Java VM.
//
// Бинарный Qt для Android рассчитан на то, что его загрузила JVM: QCoreApplicationPrivate::init() →
// appVersion() → QJniEnvironment::getJniEnv() делает vm->GetEnv() без проверки vm != nullptr и падает.
// Сеттера у глобального JavaVM* нет (только QtAndroidPrivate::javaVM()).
//
// Обход: подставляем заглушку JavaVM, у которой GetEnv возвращает JNI_EVERSION. Тогда getJniEnv()
// возвращает nullptr, QJniEnvironment::isValid() == false, и все проверки Qt работают как «Java нет».
#pragma once

#include <QString>

// Вызвать до создания QGuiApplication. Возвращает true при успехе, иначе — описание ошибки в *error.
bool installFakeJavaVM(QString *error = nullptr);
