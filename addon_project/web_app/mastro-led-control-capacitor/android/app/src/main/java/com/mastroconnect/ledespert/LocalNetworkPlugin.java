package com.mastroconnect.ledespert;

import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.os.Build;
import com.getcapacitor.JSArray;
import com.getcapacitor.JSObject;
import com.getcapacitor.PermissionState;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.getcapacitor.annotation.Permission;
import com.getcapacitor.annotation.PermissionCallback;
import java.net.Inet4Address;
import java.net.InterfaceAddress;
import java.net.NetworkInterface;
import java.util.Collections;
import java.util.HashMap;
import java.util.Map;

@CapacitorPlugin(
    name = "LocalNetwork",
    permissions = @Permission(alias = "localNetwork", strings = { "android.permission.ACCESS_LOCAL_NETWORK" })
)
public class LocalNetworkPlugin extends Plugin {

    // Reti locali del telefono. L'interfaccia dell'hotspot non compare tra le reti di ConnectivityManager:
    // per trovarla si leggono tutte le interfacce e si scartano quelle su cui un ESP32 non può stare.
    @PluginMethod
    public void getNetworks(PluginCall call) {
        JSArray networks = new JSArray();
        try {
            Map<String, NetworkCapabilities> known = knownNetworks();
            for (NetworkInterface nic : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                String name = nic.getName();
                if (!nic.isUp() || nic.isLoopback()) continue;
                // rete mobile, VPN, tethering USB e Bluetooth
                if (name.matches("(v4-)?(rmnet|ccmni|tun|ppp|dummy|rndis|usb|ncm|bt-pan).*")) continue;
                NetworkCapabilities capabilities = known.get(name);
                if (
                    capabilities != null &&
                    (capabilities.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR) ||
                        capabilities.hasTransport(NetworkCapabilities.TRANSPORT_VPN))
                ) continue;
                for (InterfaceAddress address : nic.getInterfaceAddresses()) {
                    // solo IPv4 privati: 10.x, 172.16-31.x, 192.168.x
                    if (!(address.getAddress() instanceof Inet4Address) || !address.getAddress().isSiteLocalAddress()) continue;
                    JSObject network = new JSObject();
                    network.put("name", name);
                    network.put("ip", address.getAddress().getHostAddress());
                    network.put("prefix", address.getNetworkPrefixLength());
                    network.put("hotspot", capabilities == null);
                    networks.put(network);
                }
            }
        } catch (Exception e) {
            call.reject("Lettura delle interfacce di rete non riuscita", e);
            return;
        }
        JSObject result = new JSObject();
        result.put("networks", networks);
        call.resolve(result);
    }

    // Reti a cui il telefono è collegato come client, per nome di interfaccia.
    @SuppressWarnings("deprecation")
    private Map<String, NetworkCapabilities> knownNetworks() {
        Map<String, NetworkCapabilities> known = new HashMap<>();
        ConnectivityManager manager = (ConnectivityManager) getContext().getSystemService(Context.CONNECTIVITY_SERVICE);
        for (Network network : manager.getAllNetworks()) {
            NetworkCapabilities capabilities = manager.getNetworkCapabilities(network);
            LinkProperties link = manager.getLinkProperties(network);
            if (capabilities == null || link == null || link.getInterfaceName() == null) continue;
            known.put(link.getInterfaceName(), capabilities);
        }
        return known;
    }

    @PluginMethod
    public void ensurePermission(PluginCall call) {
        if (hasLocalNetworkAccess()) resolvePermission(call);
        else requestPermissionForAlias("localNetwork", call, "permissionResult");
    }

    @PermissionCallback
    private void permissionResult(PluginCall call) {
        resolvePermission(call);
    }

    // Il permesso esiste da Android 17 (API 37): prima l'accesso è libero.
    private boolean hasLocalNetworkAccess() {
        return Build.VERSION.SDK_INT < 37 || getPermissionState("localNetwork") == PermissionState.GRANTED;
    }

    private void resolvePermission(PluginCall call) {
        JSObject result = new JSObject();
        result.put("granted", hasLocalNetworkAccess());
        call.resolve(result);
    }
}
