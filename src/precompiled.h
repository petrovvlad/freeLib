#include <algorithm>
#include <chrono>
#include <iostream>
#include <ranges>
#include <set>
#include <typeinfo>
#include <unistd.h>
#include <unordered_set>
#include <vector>

#include <yaml-cpp/yaml.h>

#ifdef USE_QUAZIP
#ifdef QUAZIP_STATIC
#include "quazip/quazip/quazip.h"
#include "quazip/quazip/quazipfile.h"
#else
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#endif
#endif //USE_QUAZIP

#ifdef USE_LIBARCHIVE
#include <archive.h>
#include <archive_entry.h>
#endif //USE_LIBARCHIVE

#ifdef USE_DEJVULIBRE
#include <libdjvu/ddjvuapi.h>
#include <libdjvu/miniexp.h>
#endif

#include <QActionGroup>
#include <QApplication>
#include <QBuffer>
#include <QButtonGroup>
#include <QByteArray>
#include <QCloseEvent>
#include <QCollator>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDomDocument>
#include <QEvent>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIODevice>
#include <QIcon>
#include <QImage>
#include <QItemDelegate>
#include <QLabel>
#include <QLibrary>
#include <QLibraryInfo>
#include <QLineEdit>
#include <QList>
#include <QLocale>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QMetaEnum>
#include <QObject>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QProcess>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QResizeEvent>
#include <QSettings>
#include <QSharedPointer>
#include <QSortFilterProxyModel>
#include <QSplashScreen>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSslSocket>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QString>
#include <QStringBuilder>
#include <QStringList>
#include <QStyledItemDelegate>
#include <QSvgRenderer>
#include <QSystemTrayIcon>
#include <QTextBrowser>
#include <QTextStream>
#include <QThread>
#include <QTime>
#include <QTimer>
#include <QToolButton>
#include <QTranslator>
#include <QTreeWidgetItem>
#include <QUuid>
#include <QVariant>
#include <QVector>
#include <QWidget>
#include <QWidgetAction>
#include <QXmlStreamReader>
#include <QtAlgorithms>
#include <QtConcurrent>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QByteArrayView>
#endif

#ifdef USE_HTTSERVER
#include <QHttpServer>
#include <QNetworkProxy>
#include <QSslKey>
#include <QSslServer>
#include <QTcpServer>
#endif

#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
#include <QRandomGenerator>
#endif

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
#include <QPasswordDigestor>
#endif
