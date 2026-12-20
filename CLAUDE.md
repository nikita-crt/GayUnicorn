# Gay Unicorn — guía para Claude

Recompilación estática (AOT) de **Peggle** (PSP, PopCap, `NPEG00038`, módulo `simple`, build "Oct 9 2010"). Es un
**fork de Spooky Cerberus** (LEGO Harry Potter, `/home/arce/projects/SpookyCerberus`), que viene de **Cyborg Kitty**
(Rengoku II, `/home/arce/projects/CyborgKitty`) y este de **Ocean Crab** (SpongeBob,
`/home/arce/projects/psp-recomp/PSPRecomp`): el traductor PSPRecomp, el renderer Vulkan, la ventana SDL, el menú F1,
el audio SAS/ATRAC3+ y la tarjeta de memoria vienen de ahí.

## Reglas

- **Ni Ocean Crab, ni Cyborg Kitty, ni Spooky Cerberus se tocan.** Todo lo de Peggle va aquí. Los remotos
  `spookycerberus` y `cyborgkitty` son solo para traer cambios suyos si el usuario lo pide.
- **Explicar antes de tocar el codegen** (`tools/codegen_main.cpp`, `src/program_analysis.cpp`, `src/decoder.cpp`,
  `include/psprecomp/allegrex_context.hpp`) y esperar visto bueno.
- Commits chicos, Conventional Commits.
- **No subir** `profiles/peggle/original/` (ISO extraída, EBOOT descifrado), `profiles/peggle/generated/`, `out/`,
  dumps ni `psp_report_*.csv` (salen del EBOOT): son del juego (copyright). Ya están en `.gitignore`.
- Responder en español; el usuario no es programador: explicar sin jerga, código legible.
- PPSSPP es solo **referencia** de comportamiento (GPL): no copiar su código.
- `NOTES.md` es la bitácora: añadir ahí lo que se descubra.

## Compilar y correr

```bash
cmake -S . -B out/unicorn -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSPRECOMP_PROFILE=peggle -DPSPRECOMP_NATIVE_CPU=ON
TMPDIR=$PWD/out/tmp cmake --build out/unicorn --target PeggleNative -j12   # /tmp (tmpfs) se llena con las units
# corpus (tras cambiar el codegen o el EBOOT):
./out/unicorn/psp_recomp profiles/peggle/original/NPEG00038_EBOOT.ELF --auto profiles/peggle/generated 0x08804000 0x4000
./out/unicorn/profiles/peggle/PeggleNative --eboot profiles/peggle/original/NPEG00038_EBOOT.ELF \
    --game-dir profiles/peggle/original
```

Pruebas headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy PSPRECOMP_NO_FRAME_PACING=1 PSPRECOMP_DISCORD=0
PSPRECOMP_CONFIG=/dev/null PSPRECOMP_MEMORY_STICK=<carpeta del scratchpad>` y **`timeout -s KILL`** (el programa no
sale con SIGTERM). Capturas: `PSPRECOMP_WINDOW_SHOT=<bmp> PSPRECOMP_WINDOW_SHOT_AT=<n,...>`.

## Datos del juego

- ISO del usuario: `/mnt/BIG_GAMES/ROMS/PSP/Peggle/Peggle.iso`. EBOOT cifrado (`~PSP`, `BOOT.BIN` en ceros);
  descifrado con PPSSPP 1.20.4 (config temporal, `[General] DumpFileTypes = 3`, Vulkan en
  `gamescope --backend headless`). Copia en `/home/arce/projects/EBOOTS/GayUnicorn/NPEG00038_EBOOT.ELF`,
  SHA-1 `1b108b31605ac3d1388f377bfaeb86e76f22ceef`.
- PRX (tipo 0xFFA0) sin nombres de sección: module info en el offset 0x290504 (paddr del primer segmento), entrada
  relativa 0x226EF4. Imports: sceSasCore, sceAtrac3plus, sceAudio, sceCtrl, sceDisplay, sceImpose, sceUmdUser,
  scePower, sceGe_user, sceRtc, sceUtility.
- `USRDIR/data/*.xpr` (data, peggle, y uno por idioma), `USRDIR/music/`, `USRDIR/images/*.gim`, `USRDIR/legal/`.

## Herencia por adaptar

El perfil `profiles/peggle` es el de LEGO Harry Potter renombrado. Siguen ahí cosas propias de LEGO que hay que
quitar o cambiar al bootear Peggle: `host/peggle_kernel.inc` (hook `peggle_stop_worker` en una dirección de LEGO),
direcciones fijas en `host/spongebob_profile.cpp` (entrada `0x08804108`, fin de imagen/arena `0x08B16000`, viewport,
frame interval) y los módulos `rengoku_*` (inertes). El launcher (`profiles/peggle/launcher/`, `-DRENGOKU_LAUNCHER=ON`)
sigue siendo el de LEGO (`.fib`, `.fmv`, History): adaptarlo después.

## Estado (2026-12-20)

Repo público https://github.com/santiagoarce-rgb/GayUnicorn (remoto `origin`). Workflows de AppImage/Windows solo
manuales hasta adaptar el launcher. **Se juega el primer nivel** (logos, título, perfil, menú, Adventure, Stage One).
Imports propios en `host/peggle_system.inc`; Peggle espera el callback de cada archivo que abre en segundo plano
(`async_finished`). Guion headless hasta el nivel en `NOTES.md`. Logo: `docs/assets/gay-unicorn.png`, dibujado por el usuario (de ahí salen los iconos, sobre negro,
`packaging/appimage/gayunicorn.png`, `packaging/windows/gayunicorn.ico` y `launcher/logo.bmp`/`icon.bmp`).
Falta: verificar sonido, el resto de niveles, adaptar el launcher.
