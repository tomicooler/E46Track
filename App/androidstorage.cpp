#include "androidstorage.h"

#ifdef Q_OS_ANDROID

#include <QCoreApplication>
#include <QDir>
#include <QFuture>
#include <QJniEnvironment>
#include <QJniObject>
#include <QStandardPaths>

namespace {

bool clearJniException(QString *outError = nullptr) {
  QJniEnvironment env;
  if (!env.checkAndClearExceptions()) {
    return false;
  }
  if (outError) {
    *outError = QStringLiteral("Android JNI error while accessing storage");
  }
  return true;
}

QJniObject contentResolver() {
  QJniObject context = QNativeInterface::QAndroidApplication::context();
  if (!context.isValid()) {
    return {};
  }
  return context.callObjectMethod("getContentResolver",
                                  "()Landroid/content/ContentResolver;");
}

} // namespace

namespace AndroidStorage {

OpenDownloadResult createDownloadFile(const QString &fileName,
                                      const QString &mimeType, bool pending) {
  OpenDownloadResult result;

  if (QNativeInterface::QAndroidApplication::sdkVersion() < 29) {
    const QStringList locations =
        QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);
    const QString base =
        locations.isEmpty() ? QStringLiteral("/tmp") : locations.first();
    const QString dirPath = base + QStringLiteral("/E46Track");
    QDir dir;
    dir.mkpath(dirPath);
    result.fallbackPath = dirPath + QLatin1Char('/') + fileName;
    result.displayName = result.fallbackPath;
    return result;
  }

  QJniObject resolver = contentResolver();
  if (!resolver.isValid()) {
    result.error = QStringLiteral("Android ContentResolver unavailable");
    return result;
  }

  QJniObject collection = QJniObject::getStaticObjectField(
      "android/provider/MediaStore$Downloads", "EXTERNAL_CONTENT_URI",
      "Landroid/net/Uri;");
  if (!collection.isValid() || clearJniException(&result.error)) {
    if (result.error.isEmpty()) {
      result.error = QStringLiteral("MediaStore.Downloads URI unavailable");
    }
    return result;
  }

  QJniObject downloadsDir = QJniObject::getStaticObjectField(
      "android/os/Environment", "DIRECTORY_DOWNLOADS", "Ljava/lang/String;");
  const QString relativePath =
      (downloadsDir.isValid() ? downloadsDir.toString()
                              : QStringLiteral("Download")) +
      QStringLiteral("/E46Track");

  QJniObject values("android/content/ContentValues");
  if (!values.isValid() || clearJniException(&result.error)) {
    if (result.error.isEmpty()) {
      result.error = QStringLiteral("Failed to create ContentValues");
    }
    return result;
  }

  auto putString = [&values](const char *key, const QString &value) {
    values.callMethod<void>(
        "put", "(Ljava/lang/String;Ljava/lang/String;)V",
        QJniObject::fromString(QString::fromLatin1(key)).object<jstring>(),
        QJniObject::fromString(value).object<jstring>());
  };
  auto putInt = [&values](const char *key, jint value) {
    QJniObject boxed = QJniObject::callStaticObjectMethod(
        "java/lang/Integer", "valueOf", "(I)Ljava/lang/Integer;", value);
    values.callMethod<void>(
        "put", "(Ljava/lang/String;Ljava/lang/Integer;)V",
        QJniObject::fromString(QString::fromLatin1(key)).object<jstring>(),
        boxed.object<jobject>());
  };

  putString("_display_name", fileName);
  putString("mime_type", mimeType);
  putString("relative_path", relativePath);
  if (pending) {
    putInt("is_pending", 1);
  }
  if (clearJniException(&result.error)) {
    return result;
  }

  QJniObject uri = resolver.callObjectMethod(
      "insert",
      "(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;",
      collection.object<jobject>(), values.object<jobject>());
  if (!uri.isValid() || clearJniException(&result.error)) {
    if (result.error.isEmpty()) {
      result.error =
          QStringLiteral("Failed to create file in Downloads/E46Track");
    }
    return result;
  }

  const QString uriString =
      uri.callObjectMethod("toString", "()Ljava/lang/String;").toString();

  QJniObject pfd = resolver.callObjectMethod(
      "openFileDescriptor",
      "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;",
      uri.object<jobject>(),
      QJniObject::fromString(QStringLiteral("w")).object<jstring>());
  if (!pfd.isValid() || clearJniException(&result.error)) {
    deleteDownload(uriString);
    if (result.error.isEmpty()) {
      result.error = QStringLiteral("Failed to open MediaStore file");
    }
    return result;
  }

  const jint fd = pfd.callMethod<jint>("detachFd", "()I");
  if (fd < 0 || clearJniException(&result.error)) {
    deleteDownload(uriString);
    if (result.error.isEmpty()) {
      result.error = QStringLiteral("Failed to detach file descriptor");
    }
    return result;
  }

  result.fd = static_cast<int>(fd);
  result.uri = uriString;
  result.displayName = relativePath + QLatin1Char('/') + fileName;
  return result;
}

bool finalizeDownload(const QString &uriString) {
  if (uriString.isEmpty() ||
      QNativeInterface::QAndroidApplication::sdkVersion() < 29) {
    return false;
  }

  QJniObject resolver = contentResolver();
  if (!resolver.isValid()) {
    return false;
  }

  QJniObject uri = QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(uriString).object<jstring>());
  if (!uri.isValid() || clearJniException()) {
    return false;
  }

  QJniObject values("android/content/ContentValues");
  QJniObject zero = QJniObject::callStaticObjectMethod(
      "java/lang/Integer", "valueOf", "(I)Ljava/lang/Integer;", jint{0});
  values.callMethod<void>(
      "put", "(Ljava/lang/String;Ljava/lang/Integer;)V",
      QJniObject::fromString(QStringLiteral("is_pending")).object<jstring>(),
      zero.object<jobject>());

  const jint updated = resolver.callMethod<jint>(
      "update",
      "(Landroid/net/Uri;Landroid/content/ContentValues;Ljava/lang/String;"
      "[Ljava/lang/String;)I",
      uri.object<jobject>(), values.object<jobject>(),
      static_cast<jstring>(nullptr), static_cast<jobjectArray>(nullptr));
  if (clearJniException()) {
    return false;
  }
  return updated > 0;
}

void deleteDownload(const QString &uriString) {
  if (uriString.isEmpty()) {
    return;
  }

  QJniObject resolver = contentResolver();
  if (!resolver.isValid()) {
    return;
  }

  QJniObject uri = QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(uriString).object<jstring>());
  if (!uri.isValid() || clearJniException()) {
    return;
  }

  resolver.callMethod<jint>(
      "delete", "(Landroid/net/Uri;Ljava/lang/String;[Ljava/lang/String;)I",
      uri.object<jobject>(), static_cast<jstring>(nullptr),
      static_cast<jobjectArray>(nullptr));
  clearJniException();
}

bool shareContentUri(const QString &uriString, const QString &mimeType,
                     const QString &chooserTitle) {
  if (uriString.isEmpty()) {
    return false;
  }

  bool ok = false;
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([&]() {
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
      return;
    }

    QJniObject resolver = context.callObjectMethod(
        "getContentResolver", "()Landroid/content/ContentResolver;");
    QJniObject uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
        QJniObject::fromString(uriString).object<jstring>());
    if (!uri.isValid() || clearJniException()) {
      return;
    }

    QJniObject actionSend = QJniObject::getStaticObjectField(
        "android/content/Intent", "ACTION_SEND", "Ljava/lang/String;");
    QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
                      actionSend.object<jstring>());
    intent.callObjectMethod(
        "setType", "(Ljava/lang/String;)Landroid/content/Intent;",
        QJniObject::fromString(mimeType).object<jstring>());

    QJniObject extraStream = QJniObject::getStaticObjectField(
        "android/content/Intent", "EXTRA_STREAM", "Ljava/lang/String;");
    intent.callObjectMethod(
        "putExtra",
        "(Ljava/lang/String;Landroid/os/Parcelable;)Landroid/content/Intent;",
        extraStream.object<jstring>(), uri.object<jobject>());

    const jint grantRead = QJniObject::getStaticField<jint>(
        "android/content/Intent", "FLAG_GRANT_READ_URI_PERMISSION");
    intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;",
                            grantRead);

    if (resolver.isValid()) {
      QJniObject clipData = QJniObject::callStaticObjectMethod(
          "android/content/ClipData", "newUri",
          "(Landroid/content/ContentResolver;Ljava/lang/CharSequence;"
          "Landroid/net/Uri;)Landroid/content/ClipData;",
          resolver.object<jobject>(),
          QJniObject::fromString(chooserTitle).object<jobject>(),
          uri.object<jobject>());
      if (clipData.isValid() && !clearJniException()) {
        intent.callMethod<void>("setClipData",
                                "(Landroid/content/ClipData;)V",
                                clipData.object<jobject>());
      }
    }

    QJniObject chooser = QJniObject::callStaticObjectMethod(
        "android/content/Intent", "createChooser",
        "(Landroid/content/Intent;Ljava/lang/CharSequence;)"
        "Landroid/content/Intent;",
        intent.object<jobject>(),
        QJniObject::fromString(chooserTitle).object<jobject>());
    if (!chooser.isValid() || clearJniException()) {
      return;
    }

    chooser.callObjectMethod("addFlags", "(I)Landroid/content/Intent;",
                             grantRead);

    if (!QNativeInterface::QAndroidApplication::isActivityContext()) {
      const jint newTask = QJniObject::getStaticField<jint>(
          "android/content/Intent", "FLAG_ACTIVITY_NEW_TASK");
      chooser.callObjectMethod("addFlags", "(I)Landroid/content/Intent;",
                               newTask);
    }

    context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V",
                             chooser.object<jobject>());
    ok = !clearJniException();
  }).waitForFinished();

  return ok;
}

} // namespace AndroidStorage

#else

namespace AndroidStorage {

OpenDownloadResult createDownloadFile(const QString &, const QString &, bool) {
  return {};
}

bool finalizeDownload(const QString &) { return false; }

void deleteDownload(const QString &) {}

bool shareContentUri(const QString &, const QString &, const QString &) {
  return false;
}

} // namespace AndroidStorage

#endif
