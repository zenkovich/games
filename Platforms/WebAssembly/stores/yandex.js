// The Yandex Games adapter of a web build (tools/store_build.py yandex, the portal's Yandex Games build): the page loads
// it as o2store.js before the game. It starts the platform's SDK and gives the game globalThis.o2Store, which
// o2libs::StoreSdk calls: the loading is over, the gameplay started or stopped.
// The SDK is the platform's own /sdk.js: it is there once the archive is uploaded to the Yandex Games console, and
// missing anywhere else - then the game runs as a plain page.
(function () {
    'use strict';
    var sdk = null, queue = [];

    function run(fn) {
        if (!sdk) { queue.push(fn); return; }
        try { fn(sdk); } catch (e) { console.warn('[o2Store] yandex:', e); }
    }

    window.o2Store = {
        name: 'yandex',
        language: '',
        loadingFinished: function () { run(function (s) { s.features && s.features.LoadingAPI && s.features.LoadingAPI.ready(); }); },
        gameplayStart: function () { run(function (s) { s.features && s.features.GameplayAPI && s.features.GameplayAPI.start(); }); },
        gameplayStop: function () { run(function (s) { s.features && s.features.GameplayAPI && s.features.GameplayAPI.stop(); }); }
    };

    var script = document.createElement('script');
    script.src = '/sdk.js';
    script.async = true;
    script.onload = function () {
        window.YaGames.init().then(function (s) {
            sdk = s;
            window.o2Store.language = (s.environment && s.environment.i18n && s.environment.i18n.lang) || '';
            queue.splice(0).forEach(run);
        }, function (e) { console.warn('[o2Store] YaGames.init failed:', e); });
    };
    script.onerror = function () { console.warn('[o2Store] no Yandex Games SDK at /sdk.js: the page is not on the platform'); };
    document.head.appendChild(script);
})();
