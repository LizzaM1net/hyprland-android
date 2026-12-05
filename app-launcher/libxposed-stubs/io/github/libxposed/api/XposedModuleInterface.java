package io.github.libxposed.api;

/** compile-only stub; provided by Vector at runtime. */
public interface XposedModuleInterface {
    interface ModuleLoadedParam {
        String getProcessName();
        boolean isSystemServer();
    }

    interface PackageReadyParam {
        String getPackageName();
        ClassLoader getClassLoader();
        boolean isFirstPackage();
    }

    default void onModuleLoaded(ModuleLoadedParam param) {}

    default void onPackageReady(PackageReadyParam param) {}
}
