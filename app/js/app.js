/* Pantalla y control remoto. Solo ES5: la TV es de 2017. */
(function () {
  'use strict';
  var EFECTOS = [
    ['Color fijo', 'La tira queda quieta con tus colores.'], ['Arcoíris', 'Todos los colores recorren la tira.'], ['Ola', 'Tus colores avanzan en olas.'],
    ['Respiración', 'Sube y baja de brillo, un color a la vez.'], ['Fuego', 'Brasas que se mueven solas.'], ['Cometa', 'Una luz va y vuelve dejando cola.'],
    ['Destellos', 'Puntos de luz que aparecen y se apagan.'], ['Aurora', 'Los colores se mezclan muy despacio.'], ['Transición', 'Toda la tira pasa de un color a otro.']];
  var PALETAS = [
    ['Cálido', ['ffb060', 'ff6a1a']], ['Blanco', ['ffd2a0']], ['Atardecer', ['ff5a1f', 'ff2d6f', '5a2be2']], ['Océano', ['0050ff', '00c8ff', '00ffb0']],
    ['Bosque', ['12a838', 'a8ff3c', '008066']], ['Neón', ['ff00c8', '00e5ff', '7a00ff']], ['Navidad', ['ff1616', '10c038', 'ffc070']], ['Lavanda', ['9a6cff', 'ff7ad0']]];
  var FIJO = 0, ARCOIRIS = 1, FUEGO = 4;
  var elegido = 1, paleta = 0, velocidad = 3, brillo = 100, corriendo = false, estado = null, error = '', lineaIzq = null, vista = '', pedido = 0;
  function $(id) { return document.getElementById(id); }
  function texto(el, t) { if (el.textContent !== t) el.textContent = t; }
  function clase(el, nombre, si) { var c = (' ' + el.className + ' ').replace(' ' + nombre + ' ', ' ').replace(/^\s+|\s+$/g, ''); if (si) c = (c ? c + ' ' : '') + nombre; if (el.className !== c) el.className = c; }
  function guardar() { try { localStorage.setItem('luces.ajustes', [elegido, paleta, velocidad, brillo].join(',')); } catch (e) {} }

  /* ---- muestras dibujadas como una tira ---- */
  function atenuar(hex, n) { var v = parseInt(hex, 16); return 'rgb(' + Math.round((v >> 16) * n) + ',' + Math.round((v >> 8 & 255) * n) + ',' + Math.round((v & 255) * n) + ')'; }
  function degradado(colores) { return colores.length === 1 ? colores[0] : 'linear-gradient(90deg,' + colores.join(',') + ')'; }
  function muestra(e) {
    var c = PALETAS[paleta][1], n = c.length, i, s = [];
    if (e === ARCOIRIS) return degradado(['#f00', '#ff0', '#0f0', '#0ff', '#00f', '#f0f', '#f00']);
    if (e === FUEGO) return degradado(['#8a1000', '#ff5a00', '#b81c00', '#ff8a10', '#d83000', '#ff6a00', '#7a0c00']);
    if (e === 2) for (i = 0; i < 9; i++) s.push(atenuar(c[(i >> 1) % n], i % 2 ? 1 : 0.2));
    else if (e === 3) return degradado([atenuar(c[0], 0.12), atenuar(c[0], 1), atenuar(c[0], 0.12)]);
    else if (e === 5) return 'linear-gradient(90deg,' + atenuar(c[0], 0.08) + ' 20%,' + atenuar(c[0], 1) + ' 74%,' + atenuar(c[0], 0.08) + ' 80%)';
    else if (e === 6) for (i = 0; i < 13; i++) s.push(atenuar(c[i % n], [0.1, 1, 0.1, 0.1, 0.5, 0.1, 0.9, 0.1, 0.1, 0.1, 0.8, 0.3, 0.1][i]));
    else if (e === 7) for (i = 0; i < 7; i++) s.push(atenuar(c[i % n], [0.4, 0.9, 0.6, 1, 0.45, 0.8, 0.5][i]));
    else for (i = 0; i <= n; i++) s.push('#' + c[i % n]);
    return degradado(s);
  }

  /* ---- ordenes ---- */
  function mandarEfecto() { Motor.mandar('efecto:' + elegido + ',' + velocidad + ',' + brillo + ',' + PALETAS[paleta][1].join(',')); pedido = Date.now(); }
  function elegir(e) {
    if (estado && estado.fase === 'ninguna') { Motor.mandar('buscar'); return; }
    if (corriendo && e === elegido) { corriendo = false; Motor.mandar('parar'); }
    else { elegido = e; corriendo = true; if (estado && estado.fase === 'lista' && !estado.on) { estado.on = 1; Motor.mandar('energia:1'); } mandarEfecto(); }
    guardar(); pintar();
  }
  function energia() {
    if (!estado || estado.fase !== 'lista') { Motor.mandar('buscar'); return; }
    estado.on = estado.on ? 0 : 1; pedido = Date.now(); Motor.mandar('energia:' + estado.on); pintar();
  }
  function ajustar(id, cambio) {
    if (id === 'velocidad') velocidad = Math.max(1, Math.min(5, velocidad + cambio)); else brillo = Math.max(10, Math.min(100, brillo + cambio * 10));
    guardar(); if (corriendo) mandarEfecto(); pintar();
  }

  /* ---- pantalla ---- */
  function barras(id, llenas, total) { var h = $(id).lastChild.childNodes, i; for (i = 0; i < total; i++) h[i].className = i < llenas ? 'si' : ''; $(id).setAttribute('aria-valuenow', String(llenas)); }
  function pintar() {
    var f = estado ? estado.fase : 'buscando', on = !!(estado && estado.on), i, h, t, n = '', nombre = estado && estado.modelo ? ' ' + estado.modelo : '';
    if (error) { t = 'No se pudo usar la red'; n = error; }
    else if (f === 'ninguna') { t = 'No encuentro tu luz'; n = 'Conéctala, activa Control LAN en Govee Home y usa la misma red de la TV.'; }
    else if (f === 'puerto') { t = 'Otra app está usando las luces'; n = 'Cierra AirTizen y vuelve aquí.'; }
    else if (f !== 'lista') { t = 'Buscando tu luz'; n = 'Tarda unos segundos.'; }
    else if (!on) { t = 'Luces apagadas'; n = 'Govee' + nombre; }
    else if (corriendo) { t = EFECTOS[elegido][0]; n = EFECTOS[elegido][1] + ' Vuelve a pulsar OK para quitarlo.'; }
    else { t = 'Luces prendidas'; n = 'Govee' + nombre + '. Elige un efecto.'; }
    if (f === 'lista' && estado.ciego) n = 'Otra app usa la conexión: no puedo ver si la luz está prendida, pero sí manejarla.';
    texto($('titulo'), t); texto($('nota'), n);
    texto($('energia'), f === 'ninguna' ? 'Buscar de nuevo' : f !== 'lista' ? 'Buscando…' : on ? 'Apagar' : 'Prender');
    h = $('efectos').childNodes; for (i = 0; i < h.length; i++) { clase(h[i], 'activo', corriendo && on && i === elegido); h[i].lastChild.style.background = muestra(i); }
    h = $('colores').childNodes; for (i = 0; i < h.length; i++) clase(h[i], 'activo', i === paleta);
    var propios = corriendo && (elegido === ARCOIRIS || elegido === FUEGO);
    clase($('colores'), 'propios', propios); texto($('titulo-colores'), propios ? EFECTOS[elegido][0] + ' usa sus propios colores' : 'Colores');
    clase($('velocidad'), 'quieta', corriendo && elegido === FIJO);
    barras('velocidad', velocidad, 5); barras('brillo', brillo / 10, 10);
    clase($('otra'), 'oculto', !(estado && estado.luces > 1));
    if (estado && estado.luces > 1) texto($('otra'), 'Usar otra luz (' + (estado.luz + 1) + ' de ' + estado.luces + ')');
  }
  var lienzo, zonas;
  function pintarTira(colores) {
    var i, c;
    if (!colores || colores === vista) return;
    vista = colores;
    for (i = 0; i < 10; i++) { c = '#' + colores.substr(i * 6, 6); zonas[i].style.backgroundColor = c; lienzo.fillStyle = c; lienzo.fillRect(i, 0, 1, 1); }
  }
  function recibir(d) {
    var antes = estado, on = estado && estado.on;
    estado = d; error = '';
    if (Date.now() - pedido < 1500 && antes && d.fase === 'lista') estado.on = on; /* la orden va en camino */
    pintarTira(d.fase === 'lista' ? d.colores : '000000000000000000000000000000000000000000000000000000000000');
    if (!antes || antes.fase !== d.fase || on !== estado.on || antes.luces !== d.luces || antes.luz !== d.luz || antes.modelo !== d.modelo || antes.ciego !== d.ciego) {
      if (d.fase === 'lista' && antes && antes.fase !== 'lista' && corriendo) mandarEfecto();
      pintar();
    }
  }

  /* ---- control remoto: dos columnas y el boton de arriba ---- */
  function izquierda() { return $('efectos').childNodes; }
  function visibles() { var r = [$('energia')], h = $('colores').childNodes, i; for (i = 0; i < h.length; i++) r.push(h[i]); r.push($('velocidad'), $('brillo')); if (estado && estado.luces > 1) r.push($('otra')); return r; }
  function indice(lista, el) { for (var i = 0; i < lista.length; i++) if (lista[i] === el) return i; return -1; }
  function mover(tecla) {
    var el = document.activeElement, iz = izquierda(), de = visibles(), a = indice(iz, el), b = indice(de, el), P = PALETAS.length;
    if (a < 0 && b < 0) { iz[elegido].focus(); return; }
    if (a >= 0) {
      lineaIzq = a;
      if (tecla === 38) (a ? iz[a - 1] : de[0]).focus();
      else if (tecla === 40 && a < iz.length - 1) iz[a + 1].focus();
      else if (tecla === 39) de[a < 4 ? 1 + a * 2 : Math.min(1 + P + (a > 6 ? 1 : 0), de.length - 1)].focus();
      return;
    }
    if ((el.id === 'velocidad' || el.id === 'brillo') && (tecla === 37 || tecla === 39)) {
      if (tecla === 37 && (el.id === 'velocidad' ? velocidad === 1 : brillo === 10)) iz[el.id === 'velocidad' ? 6 : 7].focus(); else ajustar(el.id, tecla === 37 ? -1 : 1);
      return;
    }
    if (b === 0) { if (tecla === 40) de[2].focus(); else if (tecla === 37) iz[0].focus(); return; }
    if (b <= P) {
      if (tecla === 37) { if (b % 2) iz[(b - 1) / 2].focus(); else de[b - 1].focus(); }
      else if (tecla === 39) { if (b % 2) de[b + 1].focus(); }
      else if (tecla === 38) de[b > 2 ? b - 2 : 0].focus();
      else de[b + 2 <= P ? b + 2 : P + 1].focus();
      return;
    }
    if (tecla === 38) de[b === P + 1 ? P - 1 : b - 1].focus();
    else if (tecla === 40 && b < de.length - 1) de[b + 1].focus();
    else if (tecla === 37) iz[iz.length - 1].focus();
  }
  function aceptar(el) {
    var a = indice(izquierda(), el), b = indice($('colores').childNodes, el);
    if (a >= 0) elegir(a);
    else if (b >= 0) { paleta = b; guardar(); if (corriendo && (elegido === ARCOIRIS || elegido === FUEGO)) elegido = 7; if (corriendo) mandarEfecto(); pintar(); }
    else if (el === $('energia')) energia();
    else if (el === $('otra')) Motor.mandar('luz:' + (estado.luz + 1) % estado.luces);
  }
  function salir() {
    Motor.mandar('salir');
    setTimeout(function () { try { window.tizen.application.getCurrentApplication().exit(); } catch (e) {} }, 500);
  }
  function tecla(e) {
    var k = e.keyCode;
    if (k >= 37 && k <= 40) mover(k);
    else if (k === 13) aceptar(document.activeElement);
    else if (k === 403) energia();
    else if (k === 10009 || k === 27) salir();
    else return;
    e.preventDefault();
  }

  window.onload = function () {
    var i, el, m, g;
    try { g = /^([0-8]),([0-7]),([1-5]),(\d0|100)$/.exec(localStorage.getItem('luces.ajustes') || ''); } catch (e) {}
    if (g) { elegido = +g[1]; paleta = +g[2]; velocidad = +g[3]; brillo = +g[4] || 100; }
    lienzo = $('reflejo').getContext('2d');
    for (i = 0; i < 10; i++) { el = document.createElement('i'); el.style.left = i * 192 + 'px'; $('tira').appendChild(el); }
    zonas = $('tira').childNodes;
    for (i = 0; i < EFECTOS.length; i++) { el = document.createElement('button'); el.className = 'efecto'; el.appendChild(document.createTextNode(EFECTOS[i][0])); el.appendChild(document.createElement('i')); $('efectos').appendChild(el); }
    for (i = 0; i < PALETAS.length; i++) {
      el = document.createElement('button'); el.className = 'color'; m = document.createElement('span'); m.textContent = PALETAS[i][0]; el.appendChild(m);
      m = document.createElement('i'); m.style.background = degradado(PALETAS[i][1].map(function (c) { return '#' + c; })); el.appendChild(m); $('colores').appendChild(el);
    }
    [['velocidad', 5], ['brillo', 10]].forEach(function (p) { var k, b; for (k = 0; k < p[1]; k++) { b = document.createElement('i'); b.style.width = 456 / p[1] - 6 + 'px'; $(p[0]).lastChild.appendChild(b); } });
    pintarTira('000000000000000000000000000000000000000000000000000000000000'); pintar(); izquierda()[elegido].focus();
    document.addEventListener('keydown', tecla, false);
    document.addEventListener('click', function (e) { var n = e.target; while (n && n !== document.body && n.tagName !== 'BUTTON') n = n.parentNode; if (n && n.tagName === 'BUTTON') { n.focus(); aceptar(n); } }, false);
    /* Al ir a otra app la luz recupera su color; al volver, sigue el efecto. */
    document.addEventListener('visibilitychange', function () { if (document.hidden) Motor.mandar('salir'); else { Motor.saludar(); if (corriendo) mandarEfecto(); } }, false);
    try { window.tizen.tvinputdevice.registerKey('ColorF0Red'); } catch (e2) {}
    Motor.alCambiar = recibir;
    Motor.alFallar = function (t) { error = t; pintar(); };
    Motor.empezar();
  };
})();
