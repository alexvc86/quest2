# QuestDirect — fuentes visuales

## Cine 3D

- Fuente editable: `source/cinema-v1.blend`.
- Generador reproducible: `../scripts/build-cinema.py`, ejecutado con Blender 5.1.2 en modo background.
- Modelo runtime: `../android/app/src/main/assets/cinema-v1.mesh`, formato QDC1, 19.016 triángulos. Cada vértice contiene posición, normal, albedo, emisión e iluminación ambiental estática aproximada. No es un bake de GI de Cycles.
- Previsualización: `source/cinema-preview.png`; render de referencia en Cycles. El render GLES usa iluminación simplificada y luz dinámica del vídeo, por lo que la captura real del visor es la referencia final.
- La pantalla no forma parte del modelo: se mantiene en su capa OpenXR independiente, plana o curva.

## Nebulosa

- Asset empaquetado: `../android/app/src/main/assets/nebula-v1.png`.
- Creado con la herramienta integrada `image_gen` el 5 de diciembre de 2026, usando como referencia estética el collage de nebulosas aportado por el usuario. Es arte generado, no una fotografía astronómica.
- Textura panorámica 2:1, filtrado trilineal con mipmaps; sin animación temporal ni estrellas puntuales procedurales. Los polos y la unión posterior se atenúan en el shader.
- No se utiliza la imagen del usuario como textura ni se distribuye su collage.

Prompt utilizado (herramienta integrada; sin CLI/API):

> Use case: stylized-concept. Asset type: seamless 360-degree equirectangular sky texture for a seated VR game theater, 2:1 landscape panorama. Create a rich photorealistic astronomical nebula environment inspired by the attached reference collage of telescope nebula photographs: immense flowing clouds of purple, muted rose, cyan and warm amber gas, intricate soft cosmic dust filaments with strong large-scale structure and deep navy negative space. Viewer floats IN OPEN SPACE, not inside a tunnel or sphere. No ground, architecture, planets, spacecraft, screen, text, collage borders or UI. One continuous panorama. Comfortable low-key luminous gas, avoid pure white blown highlights. Absolutely no tiny sharp stars, pinprick dots, diffraction spikes, sparkles or high-frequency noise; all detail must be smooth and stable in VR. Broad organic cloud forms and mist provide depth. Equirectangular longitude seam: both left and right edges smoothly return to the same nearly black navy, upper and lower poles smooth dark navy. Compose the most beautiful clouds across the sides and upper mid-band with quieter central lower region for gameplay. Output a single high-quality 2:1 panoramic raster image, as wide as possible.
