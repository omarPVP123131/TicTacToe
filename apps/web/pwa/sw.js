/* Service worker de Tres en Raya: la demo se puede instalar y se juega sin
 * conexión.
 *
 * Estrategia:
 *   · Los ficheros del juego (index.html, index.js, index.wasm) van
 *     "red primero": al abrir la página se busca la versión nueva y, si no
 *     hay red, se usa la copia cacheada. Así los cambios publicados llegan
 *     en cuanto hay conexión y el modo avión sigue funcionando.
 *   · El manifest y los iconos van "caché primero": no cambian entre
 *     versiones y son baratos de servir.
 *
 * `CACHE` hay que subirlo de versión cuando cambie la lista de ASSETS o la
 * estrategia; al activarse una versión nueva se borran las cachés viejas.
 */
'use strict';

const CACHE = 'tres-en-raya-v1';

const ASSETS = [
  './index.html',
  './index.js',
  './index.wasm',
  './manifest.webmanifest',
  './icon-192.png',
  './icon-512.png',
  './icon-maskable-512.png',
  './apple-touch-icon.png',
];

self.addEventListener('install', (event) => {
  event.waitUntil(
    caches.open(CACHE)
      .then((cache) => cache.addAll(ASSETS))
      .then(() => self.skipWaiting())
  );
});

self.addEventListener('activate', (event) => {
  event.waitUntil(
    caches.keys()
      .then((keys) => Promise.all(
        keys.filter((k) => k !== CACHE).map((k) => caches.delete(k))
      ))
      .then(() => self.clients.claim())
  );
});

function putInCache(request, response) {
  if (response && response.ok) {
    const copy = response.clone();
    caches.open(CACHE).then((cache) => cache.put(request, copy));
  }
  return response;
}

self.addEventListener('fetch', (event) => {
  const request = event.request;
  if (request.method !== 'GET') return;
  const url = new URL(request.url);
  if (url.origin !== self.location.origin) return;  // nada de terceros

  const isGameFile = request.mode === 'navigate' || /\.(html|js|wasm)$/.test(url.pathname);

  if (isGameFile) {
    // Red primero, caché si falla (navegación → index.html cacheado).
    event.respondWith(
      fetch(request)
        .then((response) => putInCache(request, response))
        .catch(() => caches.match(request, { ignoreSearch: true })
          .then((hit) => hit || caches.match('./index.html')))
    );
    return;
  }

  // Caché primero, red de respaldo (manifest, iconos).
  event.respondWith(
    caches.match(request, { ignoreSearch: true }).then((hit) => {
      if (hit) return hit;
      return fetch(request).then((response) => putInCache(request, response));
    })
  );
});