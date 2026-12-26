// SPDX-License-Identifier: Apache-2.0
// A recording handed to another app (Android's share sheet: a mail, a chat, a drive). The other app is lent this one file, to
// read, through the app's FileProvider; res/xml/qtprovider_paths.xml keeps everything but the recordings out of its reach.
// Called by src/phone/phone_system.cpp.
package com.teknile.evre;

import android.app.Activity;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.util.Log;

import androidx.core.content.FileProvider;

import java.io.File;

public final class EvreShare {
    private EvreShare() {}

    // false: no such file, or one outside the folders the provider lends from
    public static boolean file(Context context, String path, String type) {
        if (!(context instanceof Activity)) return false;
        final Activity activity = (Activity) context;
        try {
            File file = new File(path);
            if (!file.isFile()) return false;
            Uri uri = FileProvider.getUriForFile(context, context.getPackageName() + ".qtprovider", file);
            Intent send = new Intent(Intent.ACTION_SEND).setType(type);
            send.putExtra(Intent.EXTRA_STREAM, uri);
            send.putExtra(Intent.EXTRA_SUBJECT, file.getName());
            // the share sheet's own look at the file needs the permission too: it goes with the clip
            send.setClipData(ClipData.newRawUri(file.getName(), uri));
            send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            final Intent chooser = Intent.createChooser(send, null);
            chooser.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            activity.runOnUiThread(() -> activity.startActivity(chooser));
            return true;
        } catch (RuntimeException e) {
            Log.w("EVRe", "a recording was not shared: " + e);
            return false;
        }
    }
}
