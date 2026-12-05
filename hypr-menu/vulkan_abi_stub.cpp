// Заглушки vulkan-символов Qt Gui, которых нет в qtbase-android-wayland
// (собран с -DFEATURE_vulkan=OFF), но на которые ссылается пребилд libQt6Quick.
// Меню рисуется software/wl_shm — эти функции не вызываются; нужны только линкеру.
#include <QByteArrayList>
#include <QVersionNumber>

class QVulkanInstance {
public:
    QVersionNumber apiVersion() const;
};
QVersionNumber QVulkanInstance::apiVersion() const { return {}; }

class QWindow {
public:
    void setVulkanInstance(QVulkanInstance *);
    QVulkanInstance *vulkanInstance() const;
};
void QWindow::setVulkanInstance(QVulkanInstance *) {}
QVulkanInstance *QWindow::vulkanInstance() const { return nullptr; }

class QRhiVulkanInitParams {
public:
    static QByteArrayList preferredInstanceExtensions();
};
QByteArrayList QRhiVulkanInitParams::preferredInstanceExtensions() { return {}; }

class QVulkanDefaultInstance {
public:
    enum Flag { None = 0 };
    static void setFlag(Flag, bool);
    static QVulkanInstance *instance();
};
void QVulkanDefaultInstance::setFlag(Flag, bool) {}
QVulkanInstance *QVulkanDefaultInstance::instance() { return nullptr; }
