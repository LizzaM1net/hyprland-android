// Плагин QPA "hyprheadless": регистрация интеграции под ключом hyprheadless.
#include "qhyprheadlessintegration.h"
#include <qpa/qplatformintegrationplugin.h>

QT_BEGIN_NAMESPACE

class QHyprHeadlessIntegrationPlugin : public QPlatformIntegrationPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QPA.QPlatformIntegrationFactoryInterface.5.3" FILE "hyprheadless.json")
public:
    QPlatformIntegration* create(const QString& key, const QStringList& paramList) override;
};

QPlatformIntegration* QHyprHeadlessIntegrationPlugin::create(const QString& key, const QStringList& paramList) {
    if (key.compare(QLatin1String("hyprheadless"), Qt::CaseInsensitive) == 0)
        return new QHyprHeadlessIntegration();
    Q_UNUSED(paramList);
    return nullptr;
}

QT_END_NAMESPACE

#include "main.moc"
