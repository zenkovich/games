// The Poki adapter of a web build (tools/store_build.py poki, the portal's Poki build): the page loads it as o2store.js
// before the game. It starts the Poki SDK and gives the game globalThis.o2Store, which o2libs::StoreSdk calls: the
// loading is over, the gameplay started or stopped. An ad blocker that stops the SDK leaves the game playable.
(function () {
    'use strict';
    var ready = false, queue = [];

    function run(fn) {
        if (!ready) { queue.push(fn); return; }
        if (!window.PokiSDK) return;
        try { fn(window.PokiSDK); } catch (e) { console.warn('[o2Store] poki:', e); }
    }

    function start() {
        ready = true;
        queue.splice(0).forEach(run);
    }

    window.o2Store = {
        name: 'poki',
        loadingFinished: function () { run(function (sdk) { sdk.gameLoadingFinished(); }); },
        gameplayStart: function () { run(function (sdk) { sdk.gameplayStart(); }); },
        gameplayStop: function () { run(function (sdk) { sdk.gameplayStop(); }); }
    };

    var script = document.createElement('script');
    script.src = 'https://game-cdn.poki.com/scripts/v2/poki-sdk.js';
    script.async = true;
    script.onload = function () {
        window.PokiSDK.init().then(start, function () { console.warn('[o2Store] PokiSDK.init failed (an ad blocker?): the game goes on'); start(); });
    };
    script.onerror = function () { console.warn('[o2Store] the Poki SDK did not load'); start(); };
    document.head.appendChild(script);
})();
