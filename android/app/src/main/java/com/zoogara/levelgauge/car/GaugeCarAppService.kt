package com.zoogara.levelgauge.car

import android.content.Intent
import android.content.pm.ApplicationInfo
import androidx.car.app.CarAppService
import androidx.car.app.Screen
import androidx.car.app.Session
import androidx.car.app.validation.HostValidator
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import com.zoogara.levelgauge.GaugeApp

class GaugeCarAppService : CarAppService() {
    // Release builds accept only Google's Android Auto and Automotive OS hosts (the list ships in the
    // Car App Library). Debug builds accept any host, so test tools keep working.
    override fun createHostValidator(): HostValidator =
        if (applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0) {
            HostValidator.ALLOW_ALL_HOSTS_VALIDATOR
        } else {
            HostValidator.Builder(applicationContext)
                .addAllowedHosts(androidx.car.app.R.array.hosts_allowlist_sample)
                .build()
        }

    override fun onCreateSession(): Session = GaugeSession()
}

class GaugeSession : Session() {
    init {
        // Hold the Bluetooth link for as long as the car screen is showing, even when
        // the phone app is in the background.
        lifecycle.addObserver(LifecycleEventObserver { _, event ->
            val client = (carContext.applicationContext as GaugeApp).client
            when (event) {
                Lifecycle.Event.ON_START -> if (client.hasPermissions()) client.start(OWNER)
                Lifecycle.Event.ON_STOP -> client.stop(OWNER)
                else -> {}
            }
        })
    }

    override fun onCreateScreen(intent: Intent): Screen = GaugeScreen(carContext)

    private companion object {
        const val OWNER = "car"
    }
}
