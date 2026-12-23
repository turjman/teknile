// SPDX-License-Identifier: Apache-2.0
// The app's process (AndroidManifest.xml): Qt's application, and the activity's theme before its first frame. The manifest's
// theme is the dark one, the app's own at first; with the light one chosen in Settings the activity takes EvreLight here,
// as it is made, so the app opens in its own colour (no dark flash before the light screens). The choice is noted by
// EvreService.statusBar, which the app calls at its start and whenever its theme changes: Qt's settings are not Java's to
// read.
package com.teknile.evre;

import android.app.Activity;
import android.app.Application;
import android.content.Context;
import android.os.Bundle;

import org.qtproject.qt.android.bindings.QtApplication;

public final class EvreApplication extends QtApplication implements Application.ActivityLifecycleCallbacks {
    private static final String LOOK = "evre_look";
    private static final String LIGHT = "light";

    // the app's theme, kept for the next start
    static void keepLight(Context context, boolean light) {
        context.getSharedPreferences(LOOK, Context.MODE_PRIVATE).edit().putBoolean(LIGHT, light).apply();
    }

    static int themeOf(Context context, boolean light) {
        return context.getResources().getIdentifier(light ? "EvreLight" : "EvreDark", "style", context.getPackageName());
    }

    @Override
    public void onCreate() {
        super.onCreate();
        registerActivityLifecycleCallbacks(this);
    }

    // inside Activity.onCreate, before Qt takes the window's background from the theme and before anything is drawn
    @Override
    public void onActivityCreated(Activity activity, Bundle state) {
        if (!getSharedPreferences(LOOK, Context.MODE_PRIVATE).getBoolean(LIGHT, false)) return;
        int theme = themeOf(this, true);
        if (theme != 0) activity.setTheme(theme);
    }

    @Override
    public void onActivityStarted(Activity activity) {}

    @Override
    public void onActivityResumed(Activity activity) {}

    @Override
    public void onActivityPaused(Activity activity) {}

    @Override
    public void onActivityStopped(Activity activity) {}

    @Override
    public void onActivitySaveInstanceState(Activity activity, Bundle state) {}

    @Override
    public void onActivityDestroyed(Activity activity) {}
}
