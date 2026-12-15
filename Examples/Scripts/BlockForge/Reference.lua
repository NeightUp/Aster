-- Legal deterministic replay. Uses Game:Add/Begin/Move/Drop and the real collision/clearing path.
local Reference={}
function Reference.PlayBatch(game,batch,permutation)
    local destinations={}
    for index=1,#batch do
        local item=batch[permutation and permutation[index] or index]
        assert(game:Add(item.Cells),'Reference fabrication unaffordable or illegal')
        destinations[game.collection[#game.collection].id]=item.X
    end
    assert(game:Begin(),'Reference batch could not begin')
    local delivered={}
    while game.phase=='processing' do
        local a=game.active
        local x=assert(destinations[a.piece.id])
        delivered[#delivered+1]=x
        while a.x~=x do assert(game:Move(a.x<x and 1 or -1,0),'Reference horizontal route blocked') end
        game:Drop()
    end
    assert(game.phase~='failed' and game.phase~='over','Reference failed')
    return table.concat(delivered,',')
end
function Reference.Solve(order,seed,permutations)
    WorkOrders.Validate(order)
    local c=WorkOrders.Config(order,order.RequiredReserve); c.Seed=seed or order.Seed
    local game=Game.New(c,order.Start,order)
    local trace={}
    for index,batch in ipairs(order.Reference.Batches) do trace[#trace+1]=Reference.PlayBatch(game,batch,permutations and permutations[index]) end
    game.Replay=table.concat(trace,';')
    assert(game.phase=='complete' and game.manufactured==order.Reference.Expenditure,'Reference did not complete objective')
    return game
end
