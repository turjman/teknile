// SPDX-License-Identifier: Apache-2.0
// The login tokens a person asked to be remembered on this phone (src/io/token_vault.h): AES-GCM with a key made in
// Android's Keystore, which gives it to nobody, not to the app either; a file per device's address in the folder Android
// leaves out of backups, named by the address's hash. The address is authenticated with the token: a file renamed to
// another address does not open. What fails is nothing kept, never a crash: the person types the token as before.
package com.teknile.evre;

import android.content.Context;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Log;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.GeneralSecurityException;
import java.security.KeyStore;
import java.security.MessageDigest;

import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

public final class EvreTokens {
    private static final String TAG = "EVRe", STORE = "AndroidKeyStore", KEY = "evre_tokens", CIPHER = "AES/GCM/NoPadding";
    private static final int TAG_BITS = 128, LARGEST = 4096;

    private EvreTokens() {}

    public static boolean put(Context context, String place, String token) {
        try {
            Cipher cipher = Cipher.getInstance(CIPHER);
            cipher.init(Cipher.ENCRYPT_MODE, key(true));
            cipher.updateAAD(place.getBytes(StandardCharsets.UTF_8));
            byte[] sealed = cipher.doFinal(token.getBytes(StandardCharsets.UTF_8)), iv = cipher.getIV();
            // the nonce's length, the nonce, the token sealed
            byte[] all = new byte[1 + iv.length + sealed.length];
            all[0] = (byte) iv.length;
            System.arraycopy(iv, 0, all, 1, iv.length);
            System.arraycopy(sealed, 0, all, 1 + iv.length, sealed.length);
            File file = file(context, place);
            file.getParentFile().mkdirs();
            Files.write(file.toPath(), all);
            return true;
        } catch (GeneralSecurityException | IOException | RuntimeException e) {
            Log.w(TAG, "a token was not kept: " + e.getClass().getSimpleName());
            drop(context, place);
            return false;
        }
    }

    public static String get(Context context, String place) {
        try {
            File file = file(context, place);
            if (!file.exists() || file.length() < 2 || file.length() > LARGEST) return "";
            byte[] all = Files.readAllBytes(file.toPath());
            SecretKey key = key(false);
            if (key == null) return "";
            Cipher cipher = Cipher.getInstance(CIPHER);
            cipher.init(Cipher.DECRYPT_MODE, key, new GCMParameterSpec(TAG_BITS, all, 1, all[0]));
            cipher.updateAAD(place.getBytes(StandardCharsets.UTF_8));
            return new String(cipher.doFinal(all, 1 + all[0], all.length - 1 - all[0]), StandardCharsets.UTF_8);
        } catch (GeneralSecurityException | IOException | RuntimeException e) {
            Log.w(TAG, "a token kept does not open: " + e.getClass().getSimpleName());
            return "";
        }
    }

    public static boolean has(Context context, String place) {
        return file(context, place).exists();
    }

    public static void drop(Context context, String place) {
        file(context, place).delete();
    }

    private static File file(Context context, String place) {
        StringBuilder name = new StringBuilder();
        try {
            for (byte b : MessageDigest.getInstance("SHA-256").digest(place.getBytes(StandardCharsets.UTF_8)))
                name.append(Character.forDigit((b >> 4) & 15, 16)).append(Character.forDigit(b & 15, 16));
        } catch (GeneralSecurityException e) { // every Android has SHA-256
            throw new IllegalStateException(e);
        }
        return new File(new File(context.getNoBackupFilesDir(), "tokens"), name.toString());
    }

    private static SecretKey key(boolean make) throws GeneralSecurityException, IOException {
        KeyStore store = KeyStore.getInstance(STORE);
        store.load(null);
        SecretKey key = (SecretKey) store.getKey(KEY, null);
        if (key != null || !make) return key;
        KeyGenerator maker = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, STORE);
        maker.init(new KeyGenParameterSpec.Builder(KEY, KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .build());
        return maker.generateKey();
    }
}
