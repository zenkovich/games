// The Yandex Games adapter of a web build (tools/store_build.py yandex, the portal's Yandex Games build): the page loads
// it as o2store.js before the game. It starts the platform's SDK and gives the game globalThis.o2Store, which
// o2libs::StoreSdk calls: the loading is over, the gameplay started or stopped, who plays. The payments are o2libs'
// (o2libs/Modules/Purchases/Web/yandex.js), over withSdk and askPlayer.
// The SDK is the platform's own /sdk.js: it is there once the archive is uploaded to the Yandex Games console, and
// missing anywhere else - then the game runs as a plain page.
(function () {
    'use strict';
    var sdk = null, queue = [], failure = null;

    // Runs fn(sdk) once the SDK is there; fail(reason) when it will never be
    function run(fn, fail) {
        if (failure) { if (fail) fail(failure); return; }
        if (!sdk) { queue.push([fn, fail]); return; }
        try { fn(sdk); } catch (e) { console.warn('[o2Store] yandex:', e); if (fail) fail(e); }
    }

    function settle() {
        queue.splice(0).forEach(function (item) { run(item[0], item[1]); });
    }

    function fail(reason) {
        failure = reason;
        window.o2Store.player = '';
        settle();
    }

    window.o2Store = {
        name: 'yandex',
        language: '',
        player: null,
        loadingFinished: function () { run(function (s) { s.features && s.features.LoadingAPI && s.features.LoadingAPI.ready(); }); },
        gameplayStart: function () { run(function (s) { s.features && s.features.GameplayAPI && s.features.GameplayAPI.start(); }); },
        gameplayStop: function () { run(function (s) { s.features && s.features.GameplayAPI && s.features.GameplayAPI.stop(); }); },
        withSdk: run,
        askPlayer: function () { return askPlayer(sdk); }
    };

    // The account the save and the purchases belong to: o2Store.player is null until it is known, '' for a guest
    function askPlayer(s) {
        return Promise.resolve(s.getPlayer({ scopes: false })).then(function (player) {
            var signedIn = player.isAuthorized ? player.isAuthorized() : player.getMode() !== 'lite';
            window.o2Store.player = signedIn ? String(player.getUniqueID() || '') : '';
        }).catch(function (e) {
            console.warn('[o2Store] player:', e);
            window.o2Store.player = window.o2Store.player || '';
        });
    }

    var script = document.createElement('script');
    script.src = '/sdk.js';
    script.async = true;
    script.onload = function () {
        window.YaGames.init().then(function (s) {
            sdk = s;
            window.o2Store.language = (s.environment && s.environment.i18n && s.environment.i18n.lang) || '';
            run(askPlayer, function () { window.o2Store.player = ''; });
            settle();
        }, function (e) { fail(e); console.warn('[o2Store] YaGames.init failed:', e); });
    };
    script.onerror = function () {
        console.warn('[o2Store] no Yandex Games SDK at /sdk.js: the page is not on the platform');
        fail(new Error('no Yandex Games SDK'));
    };
    document.head.appendChild(script);
})();
