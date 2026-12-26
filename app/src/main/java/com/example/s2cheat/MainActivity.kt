package com.example.s2cheat

import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.widget.Button
import android.widget.LinearLayout
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity

class MainActivity : AppCompatActivity() {

    private lateinit var statusText: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val layout = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(48, 48, 48, 48)
        }

        val title = TextView(this).apply {
            text = "S2Cheat"
            textSize = 24f
        }

        statusText = TextView(this).apply {
            text = "Проверка разрешений..."
            textSize = 14f
            setPadding(0, 32, 0, 32)
        }

        val btnOverlay = Button(this).apply {
            text = "Разрешить оверлей"
            setOnClickListener { requestOverlayPermission() }
        }

        val btnStart = Button(this).apply {
            text = "Запустить чит"
            setOnClickListener { startCheatService() }
        }

        val btnStop = Button(this).apply {
            text = "Остановить"
            setOnClickListener {
                stopService(Intent(this@MainActivity, OverlayService::class.java))
                statusText.text = "Остановлено"
            }
        }

        layout.addView(title)
        layout.addView(statusText)
        layout.addView(btnOverlay)
        layout.addView(btnStart)
        layout.addView(btnStop)
        setContentView(layout)

        updateStatus()
    }

    private fun requestOverlayPermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M && !Settings.canDrawOverlays(this)) {
            startActivity(Intent(
                Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                Uri.parse("package:$packageName")
            ))
        } else {
            statusText.text = "Разрешение уже есть"
        }
    }

    private fun startCheatService() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M && !Settings.canDrawOverlays(this)) {
            statusText.text = "Сначала разреши оверлей"
            return
        }
        startService(Intent(this, OverlayService::class.java))
        statusText.text = "Запущено"
    }

    private fun updateStatus() {
        val hasOverlay = Build.VERSION.SDK_INT < Build.VERSION_CODES.M || Settings.canDrawOverlays(this)
        statusText.text = if (hasOverlay) "Оверлей: разрешён" else "Оверлей: НЕТ разрешения"
    }

    override fun onResume() {
        super.onResume()
        updateStatus()
    }
}
