#ifndef ANDROIDSTORAGE_H
#define ANDROIDSTORAGE_H

#include <QString>

namespace AndroidStorage {

struct OpenDownloadResult {
  int fd{-1};
  QString uri;
  QString fallbackPath;
  QString displayName;
  QString error;
};

OpenDownloadResult createDownloadFile(const QString &fileName,
                                      const QString &mimeType,
                                      bool pending = false);

bool finalizeDownload(const QString &uriString);
void deleteDownload(const QString &uriString);

bool shareContentUri(const QString &uriString, const QString &mimeType,
                     const QString &chooserTitle);

} // namespace AndroidStorage

#endif // ANDROIDSTORAGE_H
