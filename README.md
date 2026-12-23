# Luces

App para TV Samsung (Tizen 3.0) que maneja una tira Govee por la red local, sin nube: prender, apagar y nueve efectos animados. La luz necesita **Control LAN** activado en Govee Home.

- `native/`: motor de efectos y red (NaCl, porque la TV no deja usar UDP desde JavaScript).
- `app/`: la pantalla.
- `tests/`: una luz simulada que revisa lo que manda la app.
- `scripts/compilar.sh`: compila y firma `Luces.wgt` en GitHub Actions. El workflow está en `compilar.yml.txt`; va en `.github/workflows/compilar.yml`.

Los efectos se mueven mientras la app está abierta. Al salir, la tira recupera el color que tenía.

La parte de red y los scripts de compilación parten de [AirTizen](https://github.com/MrHumanRebel/AirTizen) (MIT). El certificado de `certificates/` es el público de ese proyecto.
