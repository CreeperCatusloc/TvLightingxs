/* Puente con el modulo nativo, el unico que puede hablar por UDP con la luz. */
(function (global) {
  'use strict';
  var modulo, listo = false, cola = [], Motor = { alCambiar: null, alFallar: null };
  function guardada() { try { return global.localStorage.getItem('luces.ip') || ''; } catch (e) { return ''; } }
  function mandar(orden) { if (listo) modulo.postMessage(orden); else if (cola.length < 20) cola.push(orden); }
  function fallar(texto) { if (Motor.alFallar) Motor.alFallar(texto); }
  function cargar(ipTV) {
    var caja = document.getElementById('modulo'), i;
    Motor.saludar = function () { mandar('hola:' + guardada() + ',' + ipTV); };
    caja.addEventListener('load', function () { var c = cola; listo = true; cola = []; Motor.saludar(); for (i = 0; i < c.length; i++) mandar(c[i]); }, true);
    caja.addEventListener('error', function () { fallar('La TV no pudo cargar el módulo de red: ' + (modulo.lastError || 'sin detalle') + '.'); }, true);
    caja.addEventListener('crash', function () { fallar('El módulo de red se cerró. Sal de la app y vuelve a abrirla.'); }, true);
    caja.addEventListener('message', function (e) {
      var d; try { d = JSON.parse(e.data); } catch (x) { return; }
      if (d.ip && !d.ciego) { try { if (guardada() !== d.ip) global.localStorage.setItem('luces.ip', d.ip); } catch (y) {} }
      if (Motor.alCambiar) Motor.alCambiar(d);
    }, true);
    modulo = document.createElement('embed');
    modulo.setAttribute('type', 'application/x-nacl'); modulo.setAttribute('src', 'modulo/luces.nmf');
    modulo.setAttribute('width', '1'); modulo.setAttribute('height', '1');
    caja.appendChild(modulo);
  }
  Motor.mandar = mandar;
  Motor.saludar = function () {};
  Motor.empezar = function () {
    var redes = ['ETHERNET_NETWORK', 'WIFI_NETWORK'];
    if (!global.tizen || !global.tizen.systeminfo) { cargar(''); return; }
    (function probar(n) {
      var hecho = false, reloj;
      function sigue(d) {
        if (hecho) return; hecho = true; clearTimeout(reloj);
        if (d && /^\d{1,3}(\.\d{1,3}){3}$/.test(d.ipAddress || '') && d.ipAddress !== '0.0.0.0') cargar(d.ipAddress);
        else if (n + 1 < redes.length) probar(n + 1); else cargar('');
      }
      if (n >= redes.length) return;
      reloj = setTimeout(function () { sigue(null); }, 2500);
      try { global.tizen.systeminfo.getPropertyValue(redes[n], sigue, function () { sigue(null); }); } catch (e) { sigue(null); }
    })(0);
  };
  global.Motor = Motor;
})(window);
