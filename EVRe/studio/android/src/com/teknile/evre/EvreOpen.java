// SPDX-License-Identifier: Apache-2.0
// A map opened from another app (a chat, a mail, the files app: Open with, or Share). This activity takes the file, not the
// app's own: the other app lends it only while this one lives, and an activity of Qt's started for a file would stand in
// the other app's task, a second one in a process that can hold one. So the file is copied into the app's own folder
// (incoming/map.json, its name in map.name), then the app is brought to the front as its icon does, and finds it there
// (src/phone/map_inbox.cpp). What could not be read is left as an empty file: the app says so.
// Only content: addresses are taken, and not the app's own: another app must not make this one read its private files.
package com.teknile.evre;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

public final class EvreOpen extends Activity {
    private static final String TAG = "EVRe";
    // far more than any map; a film shared by mistake is not copied
    private static final int LARGEST = 8 * 1024 * 1024;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        final Uri uri = state == null ? fileOf(getIntent()) : null;
        if (uri == null) {
            finish();
            return;
        }
        // a mail's or a cloud's file may come slowly: not on the window's thread
        new Thread(() -> {
            take(uri);
            runOnUiThread(this::showApp);
        }, "evre-open").start();
    }

    private Uri fileOf(Intent intent) {
        if (intent == null) return null;
        Uri uri = Intent.ACTION_SEND.equals(intent.getAction()) ? (Uri) intent.getParcelableExtra(Intent.EXTRA_STREAM) : intent.getData();
        if (uri == null || !ContentResolver.SCHEME_CONTENT.equals(uri.getScheme())) return null;
        String owner = uri.getAuthority();
        return owner == null || owner.contains(getPackageName()) ? null : uri;
    }

    private void take(Uri uri) {
        File folder = new File(getFilesDir(), "incoming");
        folder.mkdirs();
        File part = new File(folder, "map.part"), map = new File(folder, "map.json");
        map.delete();
        boolean whole = false;
        try (InputStream in = getContentResolver().openInputStream(uri); FileOutputStream out = new FileOutputStream(part)) {
            byte[] piece = new byte[64 * 1024];
            int size = 0;
            for (int n; in != null && size <= LARGEST && (n = in.read(piece)) > 0; size += n) out.write(piece, 0, n);
            whole = in != null && size <= LARGEST;
        } catch (IOException | RuntimeException e) { // a provider's own faults come as RuntimeExceptions
            Log.w(TAG, "a map handed over was not read: " + e);
        }
        try {
            if (!whole) new FileOutputStream(part).close();
            try (FileOutputStream out = new FileOutputStream(new File(folder, "map.name"))) {
                out.write(nameOf(uri).getBytes(StandardCharsets.UTF_8));
            }
        } catch (IOException e) {
            Log.w(TAG, "a map handed over was not kept: " + e);
        }
        part.renameTo(map); // whole or not there: the app never reads half a file
    }

    private String nameOf(Uri uri) {
        try (Cursor row = getContentResolver().query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (row != null && row.moveToFirst() && row.getString(0) != null) return row.getString(0);
        } catch (RuntimeException e) {
            Log.w(TAG, "a map handed over has no name: " + e);
        }
        return "";
    }

    // the icon's own intent: the app that runs comes to the front as it is, else it starts
    private void showApp() {
        Intent app = getPackageManager().getLaunchIntentForPackage(getPackageName());
        if (app != null) startActivity(app);
        finish();
    }
}
