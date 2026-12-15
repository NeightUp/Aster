-- Central prototype balance. Developer scene overrides use these exact keys.
local RecoveryScale=1000000 -- Six decimal places, converted once for exact integer accounting.
local Config = {
    Width=10, Height=20, Grid=5, StartingMaterial=24, MinSize=4, MaxSize=4,
    MaxWidth=4, MaxHeight=4, MinBatch=3, Capacity=12, CellCost=1, BaseAllowance=12,
    Recovery=0.6, Carryover=12, FallSeconds=0.8, Seed=1907,
    RandomDelivery=true, OriginalOrientation=true, StartInEndless=false,
    CareerStarterMaterial=24, CareerStarterCredits=50, Developer=true
}
local function configuration(overrides)
    local c = {}
    for key,value in pairs(Config) do c[key] = value end
    for key,value in pairs(overrides or {}) do
        assert(c[key] ~= nil and key ~= 'Developer', 'Unknown configuration: '..key)
        assert(type(value) == type(c[key]), 'Invalid configuration type: '..key)
        c[key] = value
    end
    for _,key in ipairs({'Width','Height','Grid','StartingMaterial','MinSize','MaxSize','MaxWidth',
                         'MaxHeight','MinBatch','Capacity','CellCost','BaseAllowance','Carryover','Seed','CareerStarterMaterial','CareerStarterCredits'}) do
        local n = c[key]
        assert(n == math.floor(n) and n >= 0 and n <= 2147483647, 'Invalid integer: '..key)
    end
    assert(c.Width >= 1 and c.Width <= 20 and c.Height >= 4 and c.Height <= 30, 'Board limits: 1..20 by 4..30')
    assert(c.Grid >= 1 and c.Grid <= 8 and c.MinSize >= 1 and c.MinSize <= c.MaxSize and c.MaxSize <= 64, 'Invalid piece size')
    assert(c.MaxWidth >= 1 and c.MaxHeight >= 1 and c.MinBatch >= 1 and c.MinBatch <= c.Capacity and c.Capacity <= 12 and c.CellCost >= 1, 'Invalid production limits')
    assert(c.MaxWidth <= c.Grid and c.MaxHeight <= c.Grid and c.MinSize <= c.MaxWidth*c.MaxHeight, 'No manufacturable geometry')
    assert(c.MinSize <= math.min(c.Width,c.MaxWidth)*math.min(c.Height,c.MaxHeight), 'No spawnable geometry')
    assert(c.Recovery >= 0 and c.Recovery <= 1 and c.FallSeconds >= 0.05 and c.FallSeconds <= 60, 'Invalid recovery or falling speed')
    c.RecoveryUnits=math.floor(c.Recovery*RecoveryScale+0.5)
    return c
end
