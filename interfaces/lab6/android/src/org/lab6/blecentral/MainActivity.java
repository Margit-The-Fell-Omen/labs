package org.lab6.blecentral;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanRecord;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.ContentValues;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.Typeface;
import android.location.LocationManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelUuid;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.provider.Settings;
import android.util.Log;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.text.SimpleDateFormat;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.Date;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.UUID;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.zip.CRC32;

public class MainActivity extends Activity {
    private static final String TAG = "Lab6Ble";

    private static final UUID SERVICE_UUID =
            UUID.fromString("6c1f0001-5a3e-4b7a-9c2d-7e8f9a0b1c2d");
    private static final UUID DATA_UUID =
            UUID.fromString("6c1f0002-5a3e-4b7a-9c2d-7e8f9a0b1c2d");
    private static final UUID CONTROL_UUID =
            UUID.fromString("6c1f0003-5a3e-4b7a-9c2d-7e8f9a0b1c2d");
    private static final UUID CCCD_UUID =
            UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");

    private static final int REQ_PERMISSIONS = 10;
    private static final int REQ_LOCATION = 11;
    private static final int REQ_FILE = 20;

    private static final int HEADER = 12;
    private static final int T_START = 1;
    private static final int T_START_ACK = 2;
    private static final int T_ACK = 3;
    private static final int T_FIN = 4;
    private static final int T_FIN_ACK = 5;
    private static final int T_ABORT = 6;
    private static final int T_HELLO = 7;

    private static final int S_OK = 0;
    private static final int S_RESUME = 1;
    private static final int S_COMPLETE = 2;
    private static final int S_CRC_MISMATCH = 3;
    private static final int S_ERROR = 5;

    private final Handler main = new Handler(Looper.getMainLooper());
    private final ExecutorService io = Executors.newSingleThreadExecutor();
    private final SecureRandom random = new SecureRandom();
    private final ArrayDeque<WriteReq> controlQueue = new ArrayDeque<>();

    private BluetoothAdapter adapter;
    private BluetoothLeScanner scanner;
    private BluetoothGatt gatt;
    private BluetoothGattCharacteristic dataChar;
    private BluetoothGattCharacteristic ctrlChar;

    private boolean ready;
    private boolean scanning;
    private boolean connecting;
    private final Map<String, DeviceEntry> scanDevices = new LinkedHashMap<>();
    private int mtu = 23;
    private int descStep = -1;
    private WriteReq activeWrite;

    private byte[] upData;
    private byte[] upId;
    private String upName;
    private long upSize;
    private long upCrc;
    private int upNext;
    private int upAcked;
    private int upChunk = 8;
    private boolean uploading;
    private boolean awaitingStartAck;
    private boolean awaitingFinAck;
    private boolean finSent;
    private long upStarted;
    private int upRetries;
    private int nackOffset = -1;
    private int upNackCount;
    private int upLoggedTx;

    private Down down;

    private TextView statusView;
    private TextView logView;
    private ScrollView scrollView;
    private ProgressBar progressBar;
    private Button connectButton;
    private Button sendButton;

    private static final class WriteReq {
        final BluetoothGattCharacteristic ch;
        final byte[] value;
        final int type;
        final boolean data;
        final int offset;
        final int length;
        final int controlType;

        WriteReq(BluetoothGattCharacteristic ch, byte[] value, int type, boolean data,
                 int offset, int length, int controlType) {
            this.ch = ch;
            this.value = value;
            this.type = type;
            this.data = data;
            this.offset = offset;
            this.length = length;
            this.controlType = controlType;
        }
    }

    private static final class Msg {
        int type;
        byte[] id;
        long size;
        long offset;
        long crc;
        int chunk;
        int mtu;
        int status;
        String name = "";
        String reason = "";
    }

    private static final class Down {
        byte[] id;
        String name;
        long size;
        long expectedCrc;
        long received;
        long lastAck;
        ByteArrayOutputStream data;
        CRC32 crc;
    }

    private static final class DeviceEntry {
        final BluetoothDevice device;
        String label;
        int rssi;

        DeviceEntry(BluetoothDevice device, String label, int rssi) {
            this.device = device;
            this.label = label;
            this.rssi = rssi;
        }
    }

    private final Runnable scanTimeout = () -> {
        if (!scanning) {
            return;
        }
        stopScan();
        if (scanDevices.isEmpty()) {
            setStatus("No BLE devices found");
            log("Scan timed out: no BLE advertisements received");
            log("Location services enabled: " + isLocationEnabled());
            log("Location permission granted: "
                    + hasPermission(Manifest.permission.ACCESS_FINE_LOCATION));
            tryLocationFallback();
        } else {
            setStatus("No lab6 found (" + scanDevices.size() + " seen)");
            log("Scan timed out: " + scanDevices.size()
                    + " device(s) seen, choose one manually");
            showDevicePicker();
        }
    };

    private final Runnable connectTimeout = () -> {
        if (!ready && gatt != null) {
            log("Connection timed out");
            disconnect();
        }
    };

    private final Runnable mtuTimeout = () -> {
        if (!ready) {
            log("MTU request timed out, using " + mtu);
            finishReady();
        }
    };

    private final Runnable startAckTimeout = () -> {
        if (uploading && awaitingStartAck) {
            failUpload("START_ACK timeout");
        }
    };

    private final Runnable finAckTimeout = () -> {
        if (uploading && awaitingFinAck) {
            failUpload("FIN_ACK timeout");
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        buildUi();

        BluetoothManager manager =
                (BluetoothManager) getSystemService(BLUETOOTH_SERVICE);
        adapter = manager != null ? manager.getAdapter() : null;
        if (adapter == null) {
            setStatus("No Bluetooth adapter");
            log("This device has no Bluetooth adapter");
            connectButton.setEnabled(false);
        } else if (!getPackageManager().hasSystemFeature(
                PackageManager.FEATURE_BLUETOOTH_LE)) {
            setStatus("BLE is not supported");
            log("This device does not support Bluetooth LE");
            connectButton.setEnabled(false);
        }
        updateButtons();
    }

    @Override
    protected void onDestroy() {
        main.removeCallbacksAndMessages(null);
        io.shutdownNow();
        if (scanner != null && scanning) {
            try {
                scanner.stopScan(scanCallback);
            } catch (SecurityException ignored) {
            }
        }
        if (gatt != null) {
            try {
                gatt.close();
            } catch (Exception ignored) {
            }
            gatt = null;
        }
        super.onDestroy();
    }

    private void buildUi() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(16);
        root.setPadding(pad, pad, pad, pad);
        root.setFitsSystemWindows(true);
        root.setBackgroundColor(Color.rgb(250, 250, 248));

        TextView title = new TextView(this);
        title.setText("Lab6 BLE Central");
        title.setTextSize(22);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setTextColor(Color.rgb(60, 56, 54));
        root.addView(title, lpWrap());

        statusView = new TextView(this);
        statusView.setText("Not connected");
        statusView.setTextSize(14);
        statusView.setTextColor(Color.rgb(80, 73, 69));
        root.addView(statusView, lpWrap());

        LinearLayout buttons = new LinearLayout(this);
        buttons.setOrientation(LinearLayout.HORIZONTAL);
        connectButton = new Button(this);
        connectButton.setText("Scan & connect");
        connectButton.setOnClickListener(v -> onConnectClicked());
        buttons.addView(connectButton, new LinearLayout.LayoutParams(
                0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

        sendButton = new Button(this);
        sendButton.setText("Send file");
        sendButton.setEnabled(false);
        sendButton.setOnClickListener(v -> pickFile());
        buttons.addView(sendButton, new LinearLayout.LayoutParams(
                0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        root.addView(buttons, lpWrap());

        progressBar = new ProgressBar(this, null,
                android.R.attr.progressBarStyleHorizontal);
        progressBar.setMax(1000);
        root.addView(progressBar, lpWrap());

        scrollView = new ScrollView(this);
        logView = new TextView(this);
        logView.setTextSize(11);
        logView.setTypeface(Typeface.MONOSPACE);
        logView.setTextColor(Color.rgb(60, 56, 54));
        logView.setTextIsSelectable(true);
        scrollView.addView(logView);
        root.addView(scrollView, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        setContentView(root);
    }

    private LinearLayout.LayoutParams lpWrap() {
        return new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    private int dp(int value) {
        return Math.round(getResources().getDisplayMetrics().density * value);
    }

    private void onConnectClicked() {
        if (scanning) {
            stopScan();
            if (scanDevices.isEmpty()) {
                setStatus("Scan stopped");
            } else {
                showDevicePicker();
            }
            return;
        }
        if (gatt != null || ready || connecting) {
            disconnect();
            return;
        }
        if (adapter == null) {
            return;
        }
        if (!adapter.isEnabled()) {
            setStatus("Bluetooth is off");
            log("Enable Bluetooth, then tap Scan & connect again");
            return;
        }
        ensurePermissionsAndScan();
    }

    private boolean hasPermission(String permission) {
        if (Build.VERSION.SDK_INT < 23) {
            return true;
        }
        return checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
    }

    private void ensurePermissionsAndScan() {
        if (Build.VERSION.SDK_INT >= 31) {
            if (!hasPermission(Manifest.permission.BLUETOOTH_SCAN)
                    || !hasPermission(Manifest.permission.BLUETOOTH_CONNECT)) {
                requestPermissions(new String[]{
                        Manifest.permission.BLUETOOTH_SCAN,
                        Manifest.permission.BLUETOOTH_CONNECT,
                        Manifest.permission.ACCESS_FINE_LOCATION
                }, REQ_PERMISSIONS);
                return;
            }
        } else if (!hasPermission(Manifest.permission.ACCESS_FINE_LOCATION)) {
            requestPermissions(new String[]{
                    Manifest.permission.ACCESS_FINE_LOCATION
            }, REQ_PERMISSIONS);
            return;
        }
        startScan();
    }

    private boolean hasRequiredScanPermissions() {
        if (Build.VERSION.SDK_INT >= 31) {
            return hasPermission(Manifest.permission.BLUETOOTH_SCAN)
                    && hasPermission(Manifest.permission.BLUETOOTH_CONNECT);
        }
        return hasPermission(Manifest.permission.ACCESS_FINE_LOCATION);
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions,
                                           int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_LOCATION) {
            if (grantResults.length > 0
                    && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
                log("Location permission granted, scanning again");
                startScan();
            } else {
                log("Location permission denied");
                setStatus("Location permission denied");
                log("If no devices appear, enable Location and test with nRF Connect");
            }
            return;
        }
        if (requestCode != REQ_PERMISSIONS) {
            return;
        }
        if (hasRequiredScanPermissions()) {
            if (Build.VERSION.SDK_INT >= 31
                    && !hasPermission(Manifest.permission.ACCESS_FINE_LOCATION)) {
                log("Scanning with Nearby devices only (Location denied)");
            }
            startScan();
        } else {
            log("Bluetooth scan permission denied");
            setStatus("Permission denied");
        }
    }

    private boolean isLocationEnabled() {
        if (Build.VERSION.SDK_INT >= 28) {
            LocationManager manager =
                    (LocationManager) getSystemService(LOCATION_SERVICE);
            return manager != null && manager.isLocationEnabled();
        }
        try {
            int mode = Settings.Secure.getInt(getContentResolver(),
                    Settings.Secure.LOCATION_MODE);
            return mode != Settings.Secure.LOCATION_MODE_OFF;
        } catch (Exception ignored) {
            return false;
        }
    }

    private void tryLocationFallback() {
        if (!isLocationEnabled()) {
            log("Location is off; Android may return zero BLE scan results");
            new AlertDialog.Builder(this)
                    .setTitle("Location is off")
                    .setMessage("Android BLE scanning often returns no devices "
                            + "while Location services are disabled. Enable it, "
                            + "then tap Scan & connect again.")
                    .setPositiveButton("Open settings", (dialog, which) -> {
                        try {
                            startActivity(new Intent(
                                    Settings.ACTION_LOCATION_SOURCE_SETTINGS));
                        } catch (Exception ignored) {
                        }
                    })
                    .setNegativeButton("Cancel", null)
                    .show();
            return;
        }
        if (!hasPermission(Manifest.permission.ACCESS_FINE_LOCATION)) {
            log("Requesting Location permission as a BLE scan fallback");
            requestPermissions(new String[]{
                    Manifest.permission.ACCESS_FINE_LOCATION
            }, REQ_LOCATION);
            return;
        }
        log("No BLE devices found. Check laptop Peripheral advertising, "
                + "move closer, and toggle Bluetooth off/on.");
    }

    private void startScan() {
        if (adapter == null) {
            return;
        }
        if (scanner == null) {
            scanner = adapter.getBluetoothLeScanner();
        }
        if (scanner == null) {
            log("BLE scanner unavailable");
            setStatus("Scanner unavailable");
            return;
        }
        scanDevices.clear();
        scanning = true;
        setStatus("Scanning for lab6...");
        log("Scanning for service " + SERVICE_UUID);
        log("State: scanPerm="
                + hasPermission(Manifest.permission.BLUETOOTH_SCAN)
                + " connectPerm="
                + hasPermission(Manifest.permission.BLUETOOTH_CONNECT)
                + " locationPerm="
                + hasPermission(Manifest.permission.ACCESS_FINE_LOCATION)
                + " locationServices=" + isLocationEnabled());
        updateButtons();
        ScanSettings settings = new ScanSettings.Builder()
                .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
                .build();
        try {
            scanner.startScan(null, settings, scanCallback);
        } catch (SecurityException | IllegalStateException e) {
            scanning = false;
            updateButtons();
            log("Scan failed: " + e.getMessage());
            setStatus("Scan failed");
            return;
        }
        main.postDelayed(scanTimeout, 20000);
    }

    private void stopScan() {
        if (scanning && scanner != null) {
            try {
                scanner.stopScan(scanCallback);
            } catch (SecurityException ignored) {
            }
        }
        scanning = false;
        main.removeCallbacks(scanTimeout);
        updateButtons();
    }

    private final ScanCallback scanCallback = new ScanCallback() {
        @Override
        public void onScanResult(int callbackType, ScanResult result) {
            handleScanResult(result);
        }

        @Override
        public void onBatchScanResults(List<ScanResult> results) {
            for (ScanResult result : results) {
                handleScanResult(result);
            }
        }

        @Override
        public void onScanFailed(int errorCode) {
            main.post(() -> {
                log("Scan failed, error=" + errorCode);
                setStatus("Scan failed");
                stopScan();
            });
        }
    };

    private void handleScanResult(ScanResult result) {
        main.post(() -> processScanResult(result));
    }

    private void processScanResult(ScanResult result) {
        BluetoothDevice device = result.getDevice();
        String address = device.getAddress();
        ScanRecord record = result.getScanRecord();

        String name = null;
        try {
            name = device.getName();
        } catch (SecurityException ignored) {
        }
        String recordName = record != null ? record.getDeviceName() : null;
        String label = recordName != null && !recordName.isEmpty()
                ? recordName
                : (name != null && !name.isEmpty() ? name : "(unknown)");

        DeviceEntry entry = scanDevices.get(address);
        if (entry == null) {
            entry = new DeviceEntry(device, label, result.getRssi());
            scanDevices.put(address, entry);
            if (scanDevices.size() <= 40) {
                log("BLE: " + label + " " + address
                        + " rssi=" + result.getRssi() + uuidSummary(record));
            }
            setStatus("Scanning... " + scanDevices.size()
                    + " device(s), look for lab6");
        } else {
            entry.label = label;
            entry.rssi = result.getRssi();
        }

        boolean match = label.toLowerCase(Locale.US).contains("lab6");
        if (!match && record != null) {
            List<ParcelUuid> uuids = record.getServiceUuids();
            if (uuids != null) {
                for (ParcelUuid uuid : uuids) {
                    if (SERVICE_UUID.equals(uuid.getUuid())) {
                        match = true;
                        break;
                    }
                }
            }
            if (!match) {
                Map<ParcelUuid, byte[]> serviceData = record.getServiceData();
                match = serviceData != null
                        && serviceData.containsKey(new ParcelUuid(SERVICE_UUID));
            }
        }
        if (match) {
            connectTo(entry.device, entry.label);
        }
    }

    private String uuidSummary(ScanRecord record) {
        if (record == null) {
            return "";
        }
        List<ParcelUuid> uuids = record.getServiceUuids();
        if (uuids == null || uuids.isEmpty()) {
            return "";
        }
        StringBuilder text = new StringBuilder(" uuids=");
        for (int i = 0; i < uuids.size() && i < 4; i++) {
            if (i > 0) {
                text.append(',');
            }
            text.append(uuids.get(i).getUuid());
        }
        return text.toString();
    }

    private void showDevicePicker() {
        if (isFinishing() || scanDevices.isEmpty()) {
            return;
        }
        final List<DeviceEntry> entries = new ArrayList<>(scanDevices.values());
        Collections.sort(entries, (a, b) -> Integer.compare(b.rssi, a.rssi));
        final String[] labels = new String[entries.size()];
        for (int i = 0; i < entries.size(); i++) {
            DeviceEntry entry = entries.get(i);
            labels[i] = entry.label + "  " + entry.device.getAddress()
                    + "  (" + entry.rssi + " dBm)";
        }
        new AlertDialog.Builder(this)
                .setTitle("Select BLE device")
                .setItems(labels, (dialog, which) -> {
                    DeviceEntry entry = entries.get(which);
                    connectTo(entry.device, entry.label);
                })
                .setNegativeButton("Cancel", (dialog, which) ->
                        setStatus("Scan stopped"))
                .show();
    }

    private void connectTo(BluetoothDevice device, String name) {
        if (gatt != null || connecting || ready) {
            return;
        }
        stopScan();
        connecting = true;
        setStatus("Connecting to " + name + "...");
        log("Connecting to " + name + " (" + device.getAddress() + ")");
        updateButtons();
        try {
            BluetoothGatt g = device.connectGatt(
                    this, false, gattCallback, BluetoothDevice.TRANSPORT_LE);
            if (g == null) {
                connecting = false;
                setStatus("Connection failed");
                log("connectGatt returned null");
                updateButtons();
                return;
            }
            gatt = g;
        } catch (SecurityException | IllegalArgumentException e) {
            connecting = false;
            log("Connect failed: " + e.getMessage());
            setStatus("Connection failed");
            updateButtons();
            return;
        }
        main.postDelayed(connectTimeout, 15000);
    }

    private void disconnect() {
        stopScan();
        BluetoothGatt g = gatt;
        if (g != null) {
            try {
                g.disconnect();
            } catch (SecurityException ignored) {
            }
        }
        resetConnection("Disconnected");
    }

    private void resetConnection(String status) {
        ready = false;
        connecting = false;
        scanning = false;
        descStep = -1;
        mtu = 23;
        controlQueue.clear();
        activeWrite = null;
        uploading = false;
        awaitingStartAck = false;
        awaitingFinAck = false;
        finSent = false;
        upData = null;
        upId = null;
        upName = null;
        upNext = 0;
        upAcked = 0;
        nackOffset = -1;
        down = null;
        main.removeCallbacks(connectTimeout);
        main.removeCallbacks(mtuTimeout);
        main.removeCallbacks(startAckTimeout);
        main.removeCallbacks(finAckTimeout);
        main.removeCallbacks(scanTimeout);

        BluetoothGatt g = gatt;
        gatt = null;
        dataChar = null;
        ctrlChar = null;
        if (g != null) {
            try {
                g.close();
            } catch (Exception ignored) {
            }
        }
        progressBar.setProgress(0);
        setStatus(status);
        updateButtons();
    }

    private void failConnection(String message) {
        log(message);
        resetConnection("Connection failed");
    }

    private final BluetoothGattCallback gattCallback = new BluetoothGattCallback() {
        @Override
        public void onConnectionStateChange(BluetoothGatt g, int status, int newState) {
            main.post(() -> {
                if (status != BluetoothGatt.GATT_SUCCESS
                        && newState != BluetoothProfile.STATE_CONNECTED) {
                    log("GATT status=" + status + ", state=" + newState);
                }
                if (newState == BluetoothProfile.STATE_CONNECTED
                        && status == BluetoothGatt.GATT_SUCCESS) {
                    main.removeCallbacks(connectTimeout);
                    connecting = true;
                    setStatus("Discovering services...");
                    log("Connected, discovering services");
                    updateButtons();
                    try {
                        g.requestConnectionPriority(
                                BluetoothGatt.CONNECTION_PRIORITY_HIGH);
                    } catch (SecurityException ignored) {
                    }
                    if (!g.discoverServices()) {
                        failConnection("discoverServices() failed");
                    }
                } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                    log("Disconnected");
                    resetConnection("Disconnected");
                } else if (status != BluetoothGatt.GATT_SUCCESS) {
                    failConnection("Connection failed, status=" + status);
                }
            });
        }

        @Override
        public void onServicesDiscovered(BluetoothGatt g, int status) {
            main.post(() -> {
                if (status != BluetoothGatt.GATT_SUCCESS) {
                    failConnection("Service discovery failed: " + status);
                    return;
                }
                BluetoothGattService service = g.getService(SERVICE_UUID);
                if (service == null) {
                    failConnection("Lab6 service not found");
                    return;
                }
                dataChar = service.getCharacteristic(DATA_UUID);
                ctrlChar = service.getCharacteristic(CONTROL_UUID);
                if (dataChar == null || ctrlChar == null) {
                    failConnection("Data or Control characteristic missing");
                    return;
                }
                log("GATT service found");
                descStep = 0;
                enableNotify(ctrlChar, "Control");
            });
        }

        @Override
        public void onDescriptorWrite(BluetoothGatt g,
                                      BluetoothGattDescriptor descriptor, int status) {
            main.post(() -> {
                if (status != BluetoothGatt.GATT_SUCCESS) {
                    log("CCCD write failed: " + status);
                }
                descriptorDone();
            });
        }

        @Override
        public void onMtuChanged(BluetoothGatt g, int newMtu, int status) {
            main.post(() -> {
                if (status == BluetoothGatt.GATT_SUCCESS) {
                    mtu = Math.max(23, newMtu);
                }
                main.removeCallbacks(mtuTimeout);
                log("MTU=" + mtu);
                finishReady();
            });
        }

        @Override
        public void onCharacteristicWrite(BluetoothGatt g,
                                          BluetoothGattCharacteristic characteristic,
                                          int status) {
            main.post(() -> handleWriteResult(status));
        }

        @Override
        public void onCharacteristicChanged(BluetoothGatt g,
                                            BluetoothGattCharacteristic characteristic,
                                            byte[] value) {
            handleNotification(characteristic, value);
        }

        @Override
        @SuppressWarnings("deprecation")
        public void onCharacteristicChanged(BluetoothGatt g,
                                            BluetoothGattCharacteristic characteristic) {
            handleNotification(characteristic, characteristic.getValue());
        }
    };

    private void handleNotification(BluetoothGattCharacteristic characteristic,
                                    byte[] value) {
        if (value == null) {
            return;
        }
        final byte[] copy = value.clone();
        final UUID uuid = characteristic.getUuid();
        main.post(() -> {
            if (CONTROL_UUID.equals(uuid)) {
                onControlValue(copy);
            } else if (DATA_UUID.equals(uuid)) {
                onDataValue(copy);
            }
        });
    }

    private void enableNotify(BluetoothGattCharacteristic characteristic, String label) {
        if (gatt == null || characteristic == null) {
            descriptorDone();
            return;
        }
        try {
            gatt.setCharacteristicNotification(characteristic, true);
        } catch (SecurityException e) {
            log("setCharacteristicNotification failed: " + e.getMessage());
        }
        BluetoothGattDescriptor descriptor =
                characteristic.getDescriptor(CCCD_UUID);
        if (descriptor == null) {
            log("No CCCD for " + label);
            descriptorDone();
            return;
        }
        boolean ok;
        try {
            if (Build.VERSION.SDK_INT >= 33) {
                ok = gatt.writeDescriptor(descriptor,
                        BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
                        == 0;
            } else {
                descriptor.setValue(
                        BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                ok = gatt.writeDescriptor(descriptor);
            }
        } catch (SecurityException e) {
            ok = false;
        }
        if (!ok) {
            log("Failed to enable notifications for " + label);
            descriptorDone();
        }
    }

    private void descriptorDone() {
        if (descStep == 0) {
            descStep = 1;
            enableNotify(dataChar, "Data");
        } else if (descStep == 1) {
            descStep = 2;
            requestMtu();
        }
    }

    private void requestMtu() {
        if (gatt == null) {
            finishReady();
            return;
        }
        boolean ok = false;
        try {
            ok = gatt.requestMtu(517);
        } catch (SecurityException ignored) {
        }
        if (ok) {
            main.postDelayed(mtuTimeout, 2000);
        } else {
            finishReady();
        }
    }

    private int chunkSize() {
        // GATT characteristic values are capped at 512 bytes even when MTU is
        // larger (e.g. 517). 12 + payload must not exceed 512.
        return Math.max(1, Math.min(512 - HEADER, mtu - 3 - HEADER));
    }

    private void finishReady() {
        if (ready || gatt == null) {
            return;
        }
        ready = true;
        connecting = false;
        main.removeCallbacks(connectTimeout);
        main.removeCallbacks(mtuTimeout);
        upChunk = chunkSize();
        setStatus("Connected, MTU " + mtu + " - ready");
        log("Ready, chunk payload " + upChunk + " B");
        updateButtons();
        sendHello();
    }

    private void sendHello() {
        enqueueControl(encodeControl(T_HELLO, new byte[16]));
        log("-> HELLO");
    }

    private void enqueueControl(byte[] value) {
        if (ctrlChar == null) {
            log("No Control characteristic");
            return;
        }
        int controlType = value.length > 0 ? (value[0] & 0xff) : -1;
        controlQueue.add(new WriteReq(ctrlChar, value,
                BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT,
                false, -1, 0, controlType));
        pumpWrites();
    }

    private void pumpWrites() {
        if (!ready || gatt == null || activeWrite != null) {
            return;
        }
        WriteReq req = null;
        if (!controlQueue.isEmpty()) {
            req = controlQueue.poll();
        } else if (uploading && !awaitingStartAck && !awaitingFinAck) {
            if (upNext < upSize) {
                int n = (int) Math.min((long) upChunk, upSize - upNext);
                byte[] payload = Arrays.copyOfRange(upData, upNext, upNext + n);
                byte[] frame = encodeChunk(upNext, payload);
                if (upLoggedTx < 5) {
                    log("TX off=" + upNext + " payload=" + n
                            + " frame=" + frame.length
                            + " crc=" + hex32(crc32(payload))
                            + " head=" + hex(frame, 16));
                    upLoggedTx++;
                }
                req = new WriteReq(dataChar, frame,
                        BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT,
                        true, upNext, n, -1);
            } else if (!finSent) {
                finSent = true;
                awaitingFinAck = true;
                enqueueControl(encodeFin(upId, upSize, upCrc));
                log("-> FIN");
                main.removeCallbacks(finAckTimeout);
                main.postDelayed(finAckTimeout, 20000);
                return;
            }
        }
        if (req != null) {
            startWrite(req);
        }
    }

    private void startWrite(WriteReq req) {
        if (gatt == null || req.ch == null) {
            return;
        }
        boolean ok = false;
        try {
            if (Build.VERSION.SDK_INT >= 33) {
                ok = gatt.writeCharacteristic(req.ch, req.value, req.type)
                        == 0;
            } else {
                req.ch.setWriteType(req.type);
                req.ch.setValue(req.value);
                ok = gatt.writeCharacteristic(req.ch);
            }
        } catch (SecurityException e) {
            log("Write permission error: " + e.getMessage());
        }
        if (ok) {
            activeWrite = req;
            return;
        }
        if (req.data) {
            upRetries++;
            if (upRetries > 30) {
                failUpload("Data write failed");
                return;
            }
        } else {
            controlQueue.addFirst(req);
        }
        main.postDelayed(this::pumpWrites, 60);
    }

    private void handleWriteResult(int status) {
        WriteReq req = activeWrite;
        activeWrite = null;
        if (req == null) {
            return;
        }
        if (status != BluetoothGatt.GATT_SUCCESS) {
            log("Write failed: " + status);
            if (req.data) {
                upRetries++;
                if (upRetries > 30) {
                    failUpload("Data write failed");
                    return;
                }
            } else if (req.controlType == T_START || req.controlType == T_FIN) {
                failUpload("Control write failed");
                return;
            }
            main.postDelayed(this::pumpWrites, 150);
            return;
        }

        if (req.data) {
            upRetries = 0;
            if (nackOffset >= 0) {
                upNext = nackOffset;
                nackOffset = -1;
            } else {
                upNext = req.offset + req.length;
            }
            updateUploadProgress();
        }
        pumpWrites();
    }

    private void onControlValue(byte[] value) {
        Msg message = parseControl(value);
        if (message == null) {
            log("Ignoring malformed Control frame (" + value.length + " B)");
            return;
        }
        switch (message.type) {
            case T_START_ACK:
                handleStartAck(message);
                break;
            case T_ACK:
                handleAck(message);
                break;
            case T_FIN_ACK:
                handleFinAck(message);
                break;
            case T_START:
                handleIncomingStart(message);
                break;
            case T_FIN:
                handleIncomingFin(message);
                break;
            case T_ABORT:
                handleIncomingAbort(message);
                break;
            case T_HELLO:
                break;
            default:
                log("Unknown Control type " + message.type);
                break;
        }
    }

    private void onDataValue(byte[] value) {
        if (down == null) {
            return;
        }
        if (value.length < HEADER) {
            log("RX reject: short len=" + value.length + " head=" + hex(value, 16));
            sendAck(down.id, down.received, S_ERROR);
            return;
        }
        ByteBuffer buffer = ByteBuffer.wrap(value).order(ByteOrder.LITTLE_ENDIAN);
        long offset = buffer.getLong();
        long crc = buffer.getInt() & 0xffffffffL;
        byte[] payload = Arrays.copyOfRange(value, HEADER, value.length);

        if (crc32(payload) != crc) {
            log("RX reject len=" + value.length + " off=" + offset
                    + " hdrCrc=" + hex32(crc)
                    + " calcCrc=" + hex32(crc32(payload))
                    + " head=" + hex(value, 16)
                    + " tail=" + hex(Arrays.copyOfRange(value,
                            Math.max(0, value.length - 16), value.length), 16));
            sendAck(down.id, down.received, S_ERROR);
            return;
        }
        if (offset > down.received) {
            log("Chunk gap: got " + offset + ", expected " + down.received);
            sendAck(down.id, down.received, S_ERROR);
            return;
        }
        if (offset < down.received) {
            return;
        }

        down.data.write(payload, 0, payload.length);
        down.crc.update(payload);
        down.received += payload.length;
        setProgress(down.received, down.size);
        setStatus("Receiving " + down.name + " "
                + down.received + "/" + down.size + " B");

        boolean tail = down.received >= down.size
                || (down.size - down.received) < 8192;
        if (tail || down.received - down.lastAck >= 8192) {
            down.lastAck = down.received;
            sendAck(down.id, down.received, S_OK);
        }
    }

    private void handleStartAck(Msg message) {
        if (!uploading || !sameId(message.id, upId)) {
            return;
        }
        main.removeCallbacks(startAckTimeout);
        if (message.status == S_COMPLETE) {
            finishUploadSuccess("File already exists on peer (CRC32 match)");
            return;
        }
        if (message.status != S_OK && message.status != S_RESUME) {
            failUpload("START rejected, status=" + message.status);
            return;
        }
        log("<- START_ACK offset=" + message.offset
                + " mtu=" + message.mtu + " chunk=" + message.chunk);
        upAcked = (int) message.offset;
        upNext = (int) message.offset;
        if (message.mtu >= 23) {
            mtu = message.mtu;
            upChunk = chunkSize();
        }
        awaitingStartAck = false;
        upNackCount = 0;
        upStarted = System.currentTimeMillis();
        updateUploadProgress();
        pumpWrites();
    }

    private void handleAck(Msg message) {
        if (!uploading || !sameId(message.id, upId)) {
            return;
        }
        if (message.status == S_ERROR) {
            upNackCount++;
            log("<- NACK, offset=" + message.offset
                    + " chunk=" + upChunk + " nackCount=" + upNackCount);
            if (upNackCount >= 2 && upChunk > 8) {
                upChunk = Math.max(8, upChunk / 2);
                upNackCount = 0;
                log("Repeated NACK: reducing chunk to " + upChunk);
            }
            awaitingFinAck = false;
            finSent = false;
            main.removeCallbacks(finAckTimeout);
            if (activeWrite == null) {
                upNext = (int) message.offset;
                upAcked = (int) message.offset;
            } else {
                nackOffset = (int) message.offset;
            }
            updateUploadProgress();
            pumpWrites();
            return;
        }
        if (message.status == S_OK && message.offset > upAcked
                && message.offset <= upSize) {
            upAcked = (int) message.offset;
            upNackCount = 0;
        }
    }

    private void handleFinAck(Msg message) {
        if (!uploading || !sameId(message.id, upId)) {
            return;
        }
        main.removeCallbacks(finAckTimeout);
        if (message.status == S_OK) {
            finishUploadSuccess("File sent, CRC32 verified");
        } else {
            failUpload("FIN_ACK status=" + message.status);
        }
    }

    private void handleIncomingStart(Msg message) {
        if (uploading || down != null) {
            sendStartAck(message.id, S_ERROR, 0);
            log("Busy, rejected incoming START");
            return;
        }
        if (message.id == null || message.id.length != 16 || message.size < 0) {
            sendStartAck(message.id, S_ERROR, 0);
            log("Malformed START");
            return;
        }
        down = new Down();
        down.id = message.id.clone();
        down.name = sanitizeName(message.name);
        down.size = message.size;
        down.expectedCrc = message.crc;
        down.data = new ByteArrayOutputStream(
                (int) Math.min(message.size, 4L * 1024 * 1024));
        down.crc = new CRC32();
        down.received = 0;
        down.lastAck = 0;

        log("<- START " + down.name + " (" + down.size + " B, crc="
                + hex32(message.crc) + ")");
        setStatus("Receiving " + down.name + " (" + down.size + " B)");
        setProgress(0, down.size);
        sendStartAck(down.id, S_OK, 0);
        updateButtons();
    }

    private void handleIncomingFin(Msg message) {
        if (down == null || !sameId(message.id, down.id)) {
            sendFinAck(message.id, S_ERROR, 0);
            return;
        }
        long actual = down.crc.getValue() & 0xffffffffL;
        boolean ok = down.received == down.size
                && actual == message.crc
                && actual == down.expectedCrc;
        sendFinAck(down.id, ok ? S_OK : S_CRC_MISMATCH, actual);
        if (!ok) {
            log("CRC mismatch: got " + hex32(actual)
                    + ", expected " + hex32(message.crc));
            setStatus("CRC mismatch");
            down = null;
            updateButtons();
            return;
        }

        final Down completed = down;
        down = null;
        setProgress(completed.size, completed.size);
        setStatus("Received " + completed.name + ", saving...");
        log("Received " + completed.name + " (" + completed.size + " B)");
        io.execute(() -> {
            try {
                final String saved = saveIncoming(completed.name,
                        completed.data.toByteArray());
                main.post(() -> {
                    log("Saved: " + saved);
                    setStatus("Saved " + completed.name);
                    Toast.makeText(this, "Saved to " + saved,
                            Toast.LENGTH_LONG).show();
                    updateButtons();
                });
            } catch (IOException e) {
                main.post(() -> {
                    log("Save failed: " + e.getMessage());
                    setStatus("Save failed");
                    updateButtons();
                });
            }
        });
        updateButtons();
    }

    private void handleIncomingAbort(Msg message) {
        if (down != null && sameId(message.id, down.id)) {
            down = null;
            setStatus("Transfer aborted by peer");
            log("<- ABORT");
            updateButtons();
        }
        if (uploading && sameId(message.id, upId)) {
            failUpload("Aborted by peer");
        }
    }

    private void updateUploadProgress() {
        if (!uploading) {
            return;
        }
        setProgress(upNext, upSize);
        long elapsed = System.currentTimeMillis() - upStarted;
        double speed = elapsed > 0 ? upNext * 1000.0 / elapsed : 0;
        setStatus("Sending " + upName + " " + upNext + "/" + upSize + " B ("
                + String.format(Locale.US, "%.1f", speed / 1024.0) + " KiB/s)");
    }

    private void finishUploadSuccess(String message) {
        main.removeCallbacks(startAckTimeout);
        main.removeCallbacks(finAckTimeout);
        uploading = false;
        awaitingStartAck = false;
        awaitingFinAck = false;
        finSent = false;
        upData = null;
        upId = null;
        upName = null;
        nackOffset = -1;
        progressBar.setProgress(1000);
        setStatus(message);
        log(message);
        Toast.makeText(this, message, Toast.LENGTH_SHORT).show();
        updateButtons();
    }

    private void failUpload(String reason) {
        if (upId != null && ready) {
            enqueueControl(encodeAbort(upId, S_ERROR, reason));
        }
        main.removeCallbacks(startAckTimeout);
        main.removeCallbacks(finAckTimeout);
        uploading = false;
        awaitingStartAck = false;
        awaitingFinAck = false;
        finSent = false;
        upData = null;
        upId = null;
        upName = null;
        nackOffset = -1;
        setStatus("Send failed");
        log("Send failed: " + reason);
        updateButtons();
    }

    private void sendStartAck(byte[] id, int status, long offset) {
        if (id == null) {
            id = new byte[16];
        }
        ByteBuffer body = ByteBuffer.allocate(16 + 1 + 8 + 2 + 2)
                .order(ByteOrder.LITTLE_ENDIAN);
        body.put(id);
        body.put((byte) status);
        body.putLong(offset);
        body.putShort((short) mtu);
        body.putShort((short) chunkSize());
        enqueueControl(encodeControl(T_START_ACK, body.array()));
    }

    private void sendAck(byte[] id, long offset, int status) {
        if (id == null) {
            return;
        }
        ByteBuffer body = ByteBuffer.allocate(16 + 8 + 1)
                .order(ByteOrder.LITTLE_ENDIAN);
        body.put(id);
        body.putLong(offset);
        body.put((byte) status);
        enqueueControl(encodeControl(T_ACK, body.array()));
    }

    private void sendFinAck(byte[] id, int status, long crc) {
        if (id == null) {
            id = new byte[16];
        }
        ByteBuffer body = ByteBuffer.allocate(16 + 1 + 4)
                .order(ByteOrder.LITTLE_ENDIAN);
        body.put(id);
        body.put((byte) status);
        body.putInt((int) crc);
        enqueueControl(encodeControl(T_FIN_ACK, body.array()));
    }

    private void pickFile() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, REQ_FILE);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_FILE && resultCode == RESULT_OK
                && data != null && data.getData() != null) {
            sendFile(data.getData());
        }
    }

    private void sendFile(Uri uri) {
        if (!ready) {
            log("Not connected");
            return;
        }
        setStatus("Reading file...");
        io.execute(() -> {
            try {
                byte[] bytes = readAll(uri);
                String name = queryName(uri);
                CRC32 crc = new CRC32();
                crc.update(bytes);
                long value = crc.getValue() & 0xffffffffL;
                main.post(() -> startUpload(name, bytes, value));
            } catch (Exception e) {
                main.post(() -> {
                    log("Read failed: " + e.getMessage());
                    setStatus("Read failed");
                });
            }
        });
    }

    private void startUpload(String name, byte[] bytes, long crc) {
        if (bytes.length == 0) {
            log("Empty file");
            setStatus("Ready");
            return;
        }
        if (uploading || down != null) {
            log("Another transfer is in progress");
            return;
        }
        upData = bytes;
        upName = name;
        upSize = bytes.length;
        upCrc = crc;
        upId = randomId();
        upNext = 0;
        upAcked = 0;
        upChunk = chunkSize();
        uploading = true;
        awaitingStartAck = true;
        awaitingFinAck = false;
        finSent = false;
        nackOffset = -1;
        upRetries = 0;
        upNackCount = 0;
        upLoggedTx = 0;
        upStarted = System.currentTimeMillis();
        log("-> START " + name + " (" + upSize + " B, crc=" + hex32(crc) + ")");
        setStatus("Waiting for START_ACK...");
        setProgress(0, upSize);
        updateButtons();
        enqueueControl(encodeStart(upId, upSize, upChunk, upCrc, upName));
        main.removeCallbacks(startAckTimeout);
        main.postDelayed(startAckTimeout, 15000);
    }

    private byte[] readAll(Uri uri) throws IOException {
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            if (in == null) {
                throw new IOException("Cannot open input stream");
            }
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[64 * 1024];
            int n;
            while ((n = in.read(buffer)) != -1) {
                out.write(buffer, 0, n);
            }
            return out.toByteArray();
        }
    }

    private String queryName(Uri uri) {
        try (Cursor cursor = getContentResolver().query(uri,
                new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int index = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (index >= 0) {
                    String name = cursor.getString(index);
                    if (name != null && !name.isEmpty()) {
                        return name;
                    }
                }
            }
        } catch (Exception ignored) {
        }
        String last = uri.getLastPathSegment();
        return last != null && !last.isEmpty() ? last : "file.bin";
    }

    private String saveIncoming(String name, byte[] data) throws IOException {
        String safe = sanitizeName(name);
        if (Build.VERSION.SDK_INT >= 29) {
            ContentValues values = new ContentValues();
            values.put(MediaStore.MediaColumns.DISPLAY_NAME, safe);
            values.put(MediaStore.MediaColumns.MIME_TYPE, "application/octet-stream");
            values.put(MediaStore.MediaColumns.RELATIVE_PATH,
                    Environment.DIRECTORY_DOWNLOADS + "/lab6");
            values.put(MediaStore.MediaColumns.IS_PENDING, 1);
            Uri uri = getContentResolver().insert(
                    MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
            if (uri == null) {
                throw new IOException("MediaStore insert failed");
            }
            try (OutputStream out = getContentResolver().openOutputStream(uri)) {
                if (out == null) {
                    throw new IOException("MediaStore openOutputStream failed");
                }
                out.write(data);
            } catch (IOException e) {
                getContentResolver().delete(uri, null, null);
                throw e;
            }
            ContentValues done = new ContentValues();
            done.put(MediaStore.MediaColumns.IS_PENDING, 0);
            getContentResolver().update(uri, done, null, null);
            return Environment.DIRECTORY_DOWNLOADS + "/lab6/" + safe;
        }

        File base = getExternalFilesDir(Environment.DIRECTORY_DOWNLOADS);
        if (base == null) {
            base = getFilesDir();
        }
        File dir = new File(base, "lab6");
        if (!dir.exists() && !dir.mkdirs()) {
            throw new IOException("Cannot create " + dir);
        }
        File file = uniqueFile(dir, safe);
        try (FileOutputStream out = new FileOutputStream(file)) {
            out.write(data);
        }
        return file.getAbsolutePath();
    }

    private File uniqueFile(File dir, String name) {
        File file = new File(dir, name);
        if (!file.exists()) {
            return file;
        }
        int dot = name.lastIndexOf('.');
        String base = dot > 0 ? name.substring(0, dot) : name;
        String ext = dot > 0 ? name.substring(dot) : "";
        for (int i = 1; i < 10000; i++) {
            File candidate = new File(dir, base + " (" + i + ")" + ext);
            if (!candidate.exists()) {
                return candidate;
            }
        }
        return new File(dir, base + "-received" + ext);
    }

    private String sanitizeName(String name) {
        String base = new File(name == null ? "received.bin" : name).getName();
        if (base.isEmpty() || ".".equals(base) || "..".equals(base)) {
            base = "received.bin";
        }
        base = base.replaceAll("[\\\\/:*?\"<>|\\x00-\\x1F]", "_");
        if (base.length() > 200) {
            base = base.substring(0, 200);
        }
        return base;
    }

    private void updateButtons() {
        if (connectButton == null || sendButton == null) {
            return;
        }
        if (scanning) {
            connectButton.setText("Stop scan");
        } else if (gatt != null || ready || connecting) {
            connectButton.setText("Disconnect");
        } else {
            connectButton.setText("Scan & connect");
        }
        sendButton.setEnabled(ready && !uploading && down == null);
    }

    private void setStatus(String text) {
        if (statusView != null) {
            statusView.setText(text);
        }
    }

    private void setProgress(long done, long total) {
        if (progressBar == null) {
            return;
        }
        if (total <= 0) {
            progressBar.setProgress(0);
            return;
        }
        int value = (int) Math.min(1000, done * 1000 / total);
        progressBar.setProgress(Math.max(0, value));
    }

    private void log(String text) {
        Log.i(TAG, text);
        if (logView == null) {
            return;
        }
        String line = new SimpleDateFormat("HH:mm:ss", Locale.US)
                .format(new Date()) + "  " + text + "\n";
        logView.append(line);
        if (scrollView != null) {
            scrollView.post(() -> scrollView.fullScroll(ScrollView.FOCUS_DOWN));
        }
    }

    private static boolean sameId(byte[] a, byte[] b) {
        return a != null && b != null && a.length == 16 && b.length == 16
                && Arrays.equals(a, b);
    }

    private byte[] randomId() {
        byte[] id = new byte[16];
        random.nextBytes(id);
        return id;
    }

    private static String hex32(long value) {
        return String.format(Locale.US, "%08x", value & 0xffffffffL);
    }

    private static String hex(byte[] data, int max) {
        StringBuilder out = new StringBuilder();
        int count = Math.min(max, data.length);
        for (int i = 0; i < count; i++) {
            out.append(String.format(Locale.US, "%02x", data[i] & 0xff));
        }
        return out.toString();
    }

    private static long crc32(byte[] data) {
        CRC32 crc = new CRC32();
        crc.update(data);
        return crc.getValue() & 0xffffffffL;
    }

    private static byte[] encodeControl(int type, byte[] body) {
        byte[] out = new byte[3 + body.length];
        out[0] = (byte) type;
        out[1] = (byte) (body.length & 0xff);
        out[2] = (byte) ((body.length >> 8) & 0xff);
        System.arraycopy(body, 0, out, 3, body.length);
        return out;
    }

    private static byte[] encodeStart(byte[] id, long size, int chunk, long crc,
                                      String name) {
        byte[] nameBytes = name.getBytes(StandardCharsets.UTF_8);
        if (nameBytes.length > 65535) {
            nameBytes = Arrays.copyOf(nameBytes, 65535);
        }
        ByteBuffer body = ByteBuffer.allocate(
                16 + 8 + 2 + 4 + 2 + nameBytes.length)
                .order(ByteOrder.LITTLE_ENDIAN);
        body.put(id);
        body.putLong(size);
        body.putShort((short) chunk);
        body.putInt((int) crc);
        body.putShort((short) nameBytes.length);
        body.put(nameBytes);
        return encodeControl(T_START, body.array());
    }

    private static byte[] encodeFin(byte[] id, long size, long crc) {
        ByteBuffer body = ByteBuffer.allocate(16 + 8 + 4)
                .order(ByteOrder.LITTLE_ENDIAN);
        body.put(id);
        body.putLong(size);
        body.putInt((int) crc);
        return encodeControl(T_FIN, body.array());
    }

    private static byte[] encodeAbort(byte[] id, int status, String reason) {
        byte[] reasonBytes = reason.getBytes(StandardCharsets.UTF_8);
        if (reasonBytes.length > 65535) {
            reasonBytes = Arrays.copyOf(reasonBytes, 65535);
        }
        ByteBuffer body = ByteBuffer.allocate(16 + 1 + 2 + reasonBytes.length)
                .order(ByteOrder.LITTLE_ENDIAN);
        body.put(id);
        body.put((byte) status);
        body.putShort((short) reasonBytes.length);
        body.put(reasonBytes);
        return encodeControl(T_ABORT, body.array());
    }

    private static byte[] encodeChunk(long offset, byte[] payload) {
        ByteBuffer out = ByteBuffer.allocate(HEADER + payload.length)
                .order(ByteOrder.LITTLE_ENDIAN);
        out.putLong(offset);
        out.putInt((int) crc32(payload));
        out.put(payload);
        return out.array();
    }

    private static Msg parseControl(byte[] frame) {
        if (frame.length < 3) {
            return null;
        }
        int type = frame[0] & 0xff;
        int length = (frame[1] & 0xff) | ((frame[2] & 0xff) << 8);
        if (length != frame.length - 3) {
            return null;
        }
        ByteBuffer body = ByteBuffer.wrap(frame, 3, length)
                .order(ByteOrder.LITTLE_ENDIAN);
        if (body.remaining() < 16) {
            return null;
        }
        Msg message = new Msg();
        message.type = type;
        message.id = new byte[16];
        body.get(message.id);

        try {
            switch (type) {
                case T_START: {
                    if (body.remaining() < 16) {
                        return null;
                    }
                    message.size = body.getLong();
                    message.chunk = body.getShort() & 0xffff;
                    message.crc = body.getInt() & 0xffffffffL;
                    int nameLength = body.getShort() & 0xffff;
                    if (nameLength > body.remaining()) {
                        return null;
                    }
                    byte[] name = new byte[nameLength];
                    body.get(name);
                    message.name = new String(name, StandardCharsets.UTF_8);
                    break;
                }
                case T_START_ACK: {
                    if (body.remaining() < 13) {
                        return null;
                    }
                    message.status = body.get() & 0xff;
                    message.offset = body.getLong();
                    message.mtu = body.getShort() & 0xffff;
                    message.chunk = body.getShort() & 0xffff;
                    break;
                }
                case T_ACK: {
                    if (body.remaining() < 9) {
                        return null;
                    }
                    message.offset = body.getLong();
                    message.status = body.get() & 0xff;
                    break;
                }
                case T_FIN: {
                    if (body.remaining() < 12) {
                        return null;
                    }
                    message.size = body.getLong();
                    message.crc = body.getInt() & 0xffffffffL;
                    break;
                }
                case T_FIN_ACK: {
                    if (body.remaining() < 5) {
                        return null;
                    }
                    message.status = body.get() & 0xff;
                    message.crc = body.getInt() & 0xffffffffL;
                    break;
                }
                case T_ABORT: {
                    if (body.remaining() < 3) {
                        return null;
                    }
                    message.status = body.get() & 0xff;
                    int reasonLength = body.getShort() & 0xffff;
                    if (reasonLength > body.remaining()) {
                        return null;
                    }
                    byte[] reason = new byte[reasonLength];
                    body.get(reason);
                    message.reason = new String(reason, StandardCharsets.UTF_8);
                    break;
                }
                case T_HELLO:
                    break;
                default:
                    return null;
            }
        } catch (Exception e) {
            return null;
        }
        return body.hasRemaining() ? null : message;
    }
}
