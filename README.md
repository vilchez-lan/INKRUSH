# INKRUSH — Bitcrusher & Lo-Fi Distortion VST3

**INKRUSH** es un plugin de efectos de audio en formato **VST3** desarrollado en C++20 y JUCE 8 por **Vilchez**. Combina reducción de frecuencia de muestreo (*downsampling*), cuantización de bits con *dithering* TPDF, filtros analógicos suaves (`Low Pass` / `High Pass`) y retroalimentación resonante (`Feedback`) dentro de una interfaz reactiva en tinta blanca y negra.

---

## Características principales

- **CRUSH (`MIN` – `MAX`):** Reducción progresiva de frecuencia de muestreo (*Sample & Hold* desde `48 kHz` hasta `800 Hz`) acoplada a etapas internas de filtrado *ADC Anti-Aliasing* y *DAC Reconstruction* para un sonido cálido y musical sin artefactos metálicos bruscos.
- **BITS (`0%` – `100%`):** Reducción de profundidad de bits (`24-bit` hasta `1-bit`) con inyección de *Dither* triangular (TPDF) para mantener un grano analógico sedoso en voces e instrumentos.
- **FEEDBACK:** Bucle de retroalimentación corta resonante con limitación suave para texturas metálicas y robóticas.
- **LOW PASS & HIGH PASS:** Pareja de filtros estéreo suaves para esculpir el espectro de frecuencias antes o después de la trituración digital.
- **MIX:** Mezcla paralela *Dry/Wet* de `0%` a `100%`.
- **Interfaz Reactiva:** Expresiones dinámicas del personaje según el nivel de `CRUSH`, ondas de tinta reactivas al ritmo del audio y medidores de nivel `INT` / `OUT` en tiempo real (`-24 dB` a `0 dB`).
- **Gestor de Presets:** Incluye presets de fábrica (`FACTORY`) y guardado ilimitado de presets personalizados (`USER`) directamente desde el selector superior `< PRESET >`.


  
- <img width="932" height="652" alt="image" src="https://github.com/user-attachments/assets/81156853-5116-471a-9de2-535f9e38d917" />


---

## Instalación en Windows (VST3)

1. Descarga y descomprime el archivo `.zip` que contiene la carpeta **`INKRUSH.vst3`**.
2. Copia la carpeta completa **`INKRUSH.vst3`** en la ruta estándar de plugins VST3 de Windows:
   ```text
   C:\Program Files\Common Files\VST3
   ```
   *(Si Windows te pide permisos de administrador, haz clic en **Continuar**).*
3. Abre tu DAW (**FL Studio**, **Ableton Live**, **Studio One**, **Reaper**, **Cubase**, etc.).
4. Ve al gestor de plugins de tu DAW y haz clic en **Buscar nuevos plugins / Scan plugins**.
5. Busca **`INKRUSH`** (Fabricante: **Vilchez**) y cárgalo en cualquier canal del Mixer.

---

## Ubicación de Presets de Usuario

Los presets que guardes desde el menú `+ SAVE PRESET...` se almacenan automáticamente en:
```text
Documentos\Birchez\INKRUSH\Presets\
```
*(Puedes compartir tus archivos `.xml` con otros productores copiándolos en esa misma carpeta).*

---

## Licencia y Autoría

**INKRUSH v1.0.0 — Created by Vilchez © 2026.**  
Permitido su uso libre en producciones musicales comerciales y personales sin regalías adicionales. Prohibida su reventa, redistribución no autorizada o ingeniería inversa.
