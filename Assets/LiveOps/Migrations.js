// The formats of the remote configs and the steps between them (o2libs RemoteConfig.SetMigrations); the portal runs
// the same steps when it makes a config version for a new game version. A step gets the data of the format before and
// returns it in its own: balance: { 2: function (data) { data.x = data.y; delete data.y; return data; } }. Plain JS only
LiveOpsMigrations = {
    balance: {},
    offers: {},
    bank: {}
};
