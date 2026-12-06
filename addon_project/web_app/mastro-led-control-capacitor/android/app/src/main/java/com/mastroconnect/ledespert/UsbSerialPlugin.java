package com.mastroconnect.ledespert;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbManager;
import android.os.Build;
import androidx.core.content.ContextCompat;
import com.getcapacitor.JSArray;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.hoho.android.usbserial.driver.UsbSerialDriver;
import com.hoho.android.usbserial.driver.UsbSerialPort;
import com.hoho.android.usbserial.driver.UsbSerialProber;
import com.hoho.android.usbserial.util.SerialInputOutputManager;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.List;

// Seriale USB verso un ESP32 collegato al telefono con un cavo OTG (CH340, CP210x, FTDI, USB nativa CDC).
// Usata dalla procedura di benvenuto: la scheda risponde con righe di testo, che arrivano a JS
// una per evento "line". La perdita del collegamento arriva come evento "disconnected".
@CapacitorPlugin(name = "UsbSerial")
public class UsbSerialPlugin extends Plugin {

    private static final String ACTION_PERMISSION = "com.mastroconnect.ledespert.USB_PERMISSION";
    private static final int MAX_LINE_BYTES = 16384;
    private static final int WRITE_TIMEOUT_MS = 2000;

    private UsbSerialPort port;
    private SerialInputOutputManager ioManager;
    private final ByteArrayOutputStream lineBuffer = new ByteArrayOutputStream();
    private PluginCall pendingOpen;
    private UsbSerialDriver pendingDriver;
    private int pendingBaudRate;
    private BroadcastReceiver permissionReceiver;

    private UsbManager usbManager() {
        return (UsbManager) getContext().getSystemService(Context.USB_SERVICE);
    }

    private List<UsbSerialDriver> drivers() {
        return UsbSerialProber.getDefaultProber().findAllDrivers(usbManager());
    }

    // Adattatori seriali collegati (solo quelli riconosciuti dalla libreria)
    @PluginMethod
    public void listDevices(PluginCall call) {
        JSArray list = new JSArray();
        UsbManager manager = usbManager();
        for (UsbSerialDriver driver : drivers()) {
            UsbDevice device = driver.getDevice();
            JSObject item = new JSObject();
            item.put("deviceId", device.getDeviceId());
            item.put("vendorId", device.getVendorId());
            item.put("productId", device.getProductId());
            item.put("name", device.getProductName() != null ? device.getProductName() : driver.getClass().getSimpleName());
            item.put("hasPermission", manager.hasPermission(device));
            list.put(item);
        }
        JSObject result = new JSObject();
        result.put("devices", list);
        call.resolve(result);
    }

    // Apre il primo adattatore (o deviceId): se serve chiede il permesso ad Android.
    @PluginMethod
    public void open(PluginCall call) {
        closePort();
        Integer deviceId = call.getInt("deviceId");
        int baudRate = call.getInt("baudRate", 115200);
        UsbSerialDriver chosen = null;
        for (UsbSerialDriver driver : drivers()) {
            if (deviceId == null || driver.getDevice().getDeviceId() == deviceId) {
                chosen = driver;
                break;
            }
        }
        if (chosen == null) {
            call.reject("Nessun dispositivo USB seriale collegato", "NOT_FOUND");
            return;
        }
        if (usbManager().hasPermission(chosen.getDevice())) {
            openDriver(call, chosen, baudRate);
            return;
        }
        requestPermission(call, chosen, baudRate);
    }

    private void requestPermission(PluginCall call, UsbSerialDriver driver, int baudRate) {
        if (pendingOpen != null) pendingOpen.reject("Richiesta sostituita da una nuova", "CANCELLED");
        pendingOpen = call;
        pendingDriver = driver;
        pendingBaudRate = baudRate;
        if (permissionReceiver == null) {
            permissionReceiver = new BroadcastReceiver() {
                @Override
                public void onReceive(Context context, Intent intent) {
                    if (!ACTION_PERMISSION.equals(intent.getAction()) || pendingOpen == null) return;
                    PluginCall waiting = pendingOpen;
                    UsbSerialDriver target = pendingDriver;
                    pendingOpen = null;
                    pendingDriver = null;
                    if (usbManager().hasPermission(target.getDevice())) openDriver(waiting, target, pendingBaudRate);
                    else waiting.reject("Permesso USB negato", "PERMISSION_DENIED");
                }
            };
            ContextCompat.registerReceiver(
                getContext(),
                permissionReceiver,
                new IntentFilter(ACTION_PERMISSION),
                ContextCompat.RECEIVER_NOT_EXPORTED
            );
        }
        Intent intent = new Intent(ACTION_PERMISSION);
        intent.setPackage(getContext().getPackageName());
        // MUTABLE: Android aggiunge all'intent il dispositivo e l'esito
        int flags = Build.VERSION.SDK_INT >= Build.VERSION_CODES.S ? PendingIntent.FLAG_MUTABLE : 0;
        PendingIntent permissionIntent = PendingIntent.getBroadcast(getContext(), 0, intent, flags);
        usbManager().requestPermission(driver.getDevice(), permissionIntent);
    }

    private void openDriver(PluginCall call, UsbSerialDriver driver, int baudRate) {
        UsbDeviceConnection connection = usbManager().openDevice(driver.getDevice());
        if (connection == null) {
            call.reject("Impossibile aprire il dispositivo USB", "OPEN_FAILED");
            return;
        }
        UsbSerialPort opened = driver.getPorts().get(0);
        try {
            opened.open(connection);
            opened.setParameters(baudRate, 8, UsbSerialPort.STOPBITS_1, UsbSerialPort.PARITY_NONE);
            // linee a riposo: con DTR/RTS attivi il circuito di auto-reset terrebbe la scheda ferma
            setControlLines(opened, false, false);
        } catch (Exception e) {
            try {
                opened.close();
            } catch (Exception ignored) {}
            call.reject("Impossibile aprire la seriale: " + e.getMessage(), "OPEN_FAILED");
            return;
        }
        port = opened;
        synchronized (lineBuffer) {
            lineBuffer.reset();
        }
        ioManager = new SerialInputOutputManager(port, new SerialInputOutputManager.Listener() {
            @Override
            public void onNewData(byte[] data) {
                onBytes(data);
            }

            @Override
            public void onRunError(Exception e) {
                closePort();
                JSObject event = new JSObject();
                event.put("reason", e != null && e.getMessage() != null ? e.getMessage() : "scollegato");
                notifyListeners("disconnected", event);
            }
        });
        ioManager.start();
        JSObject result = new JSObject();
        result.put("deviceId", driver.getDevice().getDeviceId());
        result.put("name", driver.getDevice().getProductName());
        call.resolve(result);
    }

    // Spezza i byte in righe ('\n'); '\r' viene ignorato.
    private void onBytes(byte[] data) {
        synchronized (lineBuffer) {
            for (byte b : data) {
                if (b == '\n') {
                    String text = new String(lineBuffer.toByteArray(), StandardCharsets.UTF_8);
                    lineBuffer.reset();
                    if (text.isEmpty()) continue;
                    JSObject event = new JSObject();
                    event.put("text", text);
                    notifyListeners("line", event);
                } else if (b != '\r' && lineBuffer.size() < MAX_LINE_BYTES) {
                    lineBuffer.write(b);
                }
            }
        }
    }

    private static void setControlLines(UsbSerialPort target, boolean dtr, boolean rts) throws Exception {
        target.setDTR(dtr);
        target.setRTS(rts);
    }

    // Riavvio della scheda dal circuito di auto-reset delle DevKit: RTS attivo = EN basso.
    // DTR resta spento, cosi' GPIO0 e' alto e la scheda riparte normale (non in download).
    @PluginMethod
    public void reset(PluginCall call) {
        UsbSerialPort target = port;
        if (target == null) {
            call.reject("Seriale non aperta", "NOT_OPEN");
            return;
        }
        try {
            setControlLines(target, false, true);
            Thread.sleep(120);
            target.setRTS(false);
            call.resolve();
        } catch (Exception e) {
            call.reject("Riavvio non riuscito: " + e.getMessage(), "RESET_FAILED");
        }
    }

    @PluginMethod
    public void write(PluginCall call) {
        UsbSerialPort target = port;
        String text = call.getString("text", "");
        if (target == null) {
            call.reject("Seriale non aperta", "NOT_OPEN");
            return;
        }
        try {
            target.write(text.getBytes(StandardCharsets.UTF_8), WRITE_TIMEOUT_MS);
            call.resolve();
        } catch (Exception e) {
            call.reject("Scrittura non riuscita: " + e.getMessage(), "WRITE_FAILED");
        }
    }

    @PluginMethod
    public void close(PluginCall call) {
        closePort();
        call.resolve();
    }

    private synchronized void closePort() {
        if (ioManager != null) {
            ioManager.setListener(null);
            ioManager.stop();
            ioManager = null;
        }
        if (port != null) {
            try {
                port.close();
            } catch (Exception ignored) {}
            port = null;
        }
    }

    @Override
    protected void handleOnDestroy() {
        closePort();
        if (permissionReceiver != null) {
            try {
                getContext().unregisterReceiver(permissionReceiver);
            } catch (Exception ignored) {}
            permissionReceiver = null;
        }
        super.handleOnDestroy();
    }
}
