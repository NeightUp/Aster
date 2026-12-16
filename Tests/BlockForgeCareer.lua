-- Real career sessions and the same fabrication/processing implementation used by the UI.
local options=configuration()
local function finish(career)
    local active=assert(career.active)
    for _,batch in ipairs(active.Order.Reference.Batches) do Reference.PlayBatch(active.Game,batch) end
    assert(active.Game.phase=='complete')
    return assert(career:Settle())
end
local career=Career.New(options)
assert(not career:CanAccept(WorkOrders.Jobs[1]))
assert(career:StartTraining())
for i=1,3 do
    assert(career.active.Game:Add({{0,0},{1,0},{0,1},{1,1}}))
    assert(career:RetryTraining() and career.active.Game.material==12 and career.reserve==0 and career.credits==0)
end
local report=finish(career)
assert(report.Success and career.training==2 and career.reserve==0 and career.credits==0 and not career:Settle())
assert(career:StartTraining()); finish(career)
assert(career:StartTraining()); report=finish(career)
assert(career.trainingComplete and career.starterGranted and career.reserve==24 and career.credits==50)
assert(report.StarterMaterial==24 and report.StarterCredits==50 and not career:StartTraining())
assert(not career:Settle() and career.credits==50)
local reserve,credits=career.reserve,career.credits
assert(career:CanAccept(WorkOrders.Jobs[1]) and career:Start(WorkOrders.Jobs[1],false))
assert(not career:Start(WorkOrders.Jobs[1],false))
assert(career.active.Game.material==reserve+12)
report=finish(career)
assert(career.reserve==reserve+12 and career.credits==credits+25 and report.ReserveDelta==12)
assert(report.Base==20 and report.Bonus==5 and report.Consumed==12 and report.Recovered==12)
assert(career.completed==1 and not career:Settle())
reserve,credits=career.reserve,career.credits
assert(career:Start(WorkOrders.Jobs[3],false)); report=finish(career)
assert(career.reserve==reserve-12 and career.credits==credits+120 and report.Consumed==24)
assert(career.completed==2 and career.failed==0)
-- Accept/abandon cycles cannot farm an allocation or fractional value.
reserve,credits=career.reserve,career.credits
career.scrap=800000
for i=1,4 do
    assert(career:Start(WorkOrders.Jobs[1],false))
    assert(career.active.Game.material==reserve+12 and career.active.Game.scrap==800000)
    report=assert(career:Settle(true))
    assert(not report.Success and report.Total==0 and career.reserve==reserve and career.scrap==800000 and career.credits==credits)
    assert(not career:Settle(true))
end
-- Actual losses are settled; committing pieces then retrying cannot restore them.
assert(career:Start(WorkOrders.Jobs[3],false))
Reference.PlayBatch(career.active.Game,WorkOrders.Jobs[3].Reference.Batches[1])
Reference.PlayBatch(career.active.Game,WorkOrders.Jobs[3].Reference.Batches[2])
-- The objective is complete, but explicit abandonment still earns nothing and cannot gain materials.
report=assert(career:Settle(true)); assert(career.reserve==reserve-12 and report.Total==0)
-- A true blocked-spawn failure settles actual committed losses and no compensation.
local failing=Career.New(options)
failing.trainingComplete=true; failing.starterGranted=true; failing.reserve=1000
assert(failing:Start(WorkOrders.Jobs[1],false))
for cycle=1,8 do
    local current=failing.active.Game
    if current.phase=='failed' then break end
    for piece=1,3 do assert(current:Add({{0,0},{1,0},{0,1},{1,1}})) end
    assert(current:Begin())
    while current.phase=='processing' do current:Drop() end
end
assert(failing.active.Game.phase=='failed' and failing.active.Game.message=='SPAWN BLOCKED')
local failedReport=assert(failing:Settle())
assert(not failedReport.Success and failedReport.Total==0 and failing.reserve<1000 and failing.failed==1)
assert(not failing:Settle())
-- Carry fractional recovery through a successful ordinary job that actually earns fractions.
local fractional=Career.New(options)
fractional.trainingComplete=true; fractional.starterGranted=true; fractional.scrap=800000
local fractionalOrder={}
for key,value in pairs(WorkOrders.Jobs[1]) do fractionalOrder[key]=value end
fractionalOrder.Recovery=0.63
assert(fractional:Start(fractionalOrder,false)); finish(fractional)
assert(fractional.reserve==13 and fractional.scrap==400000)
assert(fractional:Start(WorkOrders.Jobs[1],false) and fractional.active.Game.scrap==400000)
finish(fractional); assert(fractional.scrap==400000)
-- Fractional success persistence and failure cap are one joint value cap, not two independent refunds.
local whole,scrap=Economy.Settle(5,800000,5,900000,false)
assert(whole==5 and scrap==800000)
whole,scrap=Economy.Settle(5,800000,4,900000,false)
assert(whole==4 and scrap==900000)
whole,scrap=Economy.Settle(0,500000,12,900000,false)
assert(whole==0 and scrap==500000)
-- A zero-reserve career always has a real, selectable material-positive recovery path.
career.reserve=0; career.scrap=350000
assert(career:Offers()[1]==WorkOrders.Jobs[1] and career:CanAccept(WorkOrders.Jobs[1]))
assert(not career:CanAccept(WorkOrders.Jobs[3]))
assert(career:Start(WorkOrders.Jobs[1],false)); finish(career)
assert(career.reserve==12 and career.scrap==350000)
assert(career:Start(WorkOrders.Jobs[4],false)); report=finish(career)
assert(report.ReserveDelta==24 and career.scrap==350000)
-- Waste moves with compaction; target occupancy alone never certifies residual waste.
local order=WorkOrders.Training[1]
local g=Game.New(WorkOrders.Config(order,0),{},order)
for x=1,10 do g.board[1][x]={material='standard'} end
g.board[2][1]={material='standard',waste='unique-waste'}
g:ClearRows(); assert(g.board[1][1].waste=='unique-waste')
local inspect=Objectives.Inspect(g.board,{Width=10,Height=20,Target={{0,0}}})
assert(inspect.correct==1 and inspect.missing==0 and inspect.unwanted==0 and inspect.waste==1 and not inspect.complete)
inspect=Objectives.Inspect(g.board,{Width=10,Height=20,Target={{1,0}}})
assert(inspect.missing==1 and inspect.unwanted==1)
-- Temporary target match during a batch does not finish, including with zero liquid material.
local tiny={Width=10,Height=20,Target={{4,0},{5,0},{4,1},{5,1}}}
g=Game.New(configuration({StartingMaterial=12}),{},tiny)
local square={{0,0},{1,0},{0,1},{1,1}}
for i=1,3 do assert(g:Add(square)) end
g:Begin(); g:Drop()
assert(Objectives.Inspect(g.board,tiny).complete and g.phase=='processing' and g.material==0)
g:Drop(); g:Drop(); assert(g.phase=='failed')
-- Full starting rows are legal waste; only full target rows are forbidden.
local fullStart={}
for key,value in pairs(WorkOrders.Training[1]) do fullStart[key]=value end
fullStart.Start={}
for y=0,1 do for x=0,9 do fullStart.Start[#fullStart.Start+1]={x,y,material='standard',waste=true} end end
assert(Reference.Solve(fullStart).phase=='complete')
-- Training's zero-balance success wins over the next-batch affordability check.
g=Reference.Solve(WorkOrders.Training[1])
assert(g.phase=='complete' and g.material==0)
-- Efficiency depends on consumption, not a wealthy initial reserve.
local a,b=Economy.Compensation(WorkOrders.Jobs[2],12,true)
assert(a==60 and b==15)
a,b=Economy.Compensation(WorkOrders.Jobs[2],16,true); assert(a==60 and b==0)
-- Uncapped Endless preserves stock and replenishes only expenditure; no empty-batch grant.
local endless=Game.New(configuration({StartingMaterial=100,MinBatch=1}))
assert(not endless:Begin() and endless.material==100)
assert(endless:Add(square)); endless:Begin(); endless:Drop()
assert(endless.material==100 and endless.award.base==4 and endless.award.carry==96)
-- Versioned checkpoints are data, and unfinished progress is intentionally replayed.
local profile={}
profile[1]=Saves.EncodeCareer(career)
assert(career:Start(WorkOrders.Jobs[1],false))
career.active.Game:Add(square)
profile[2]=Saves.EncodeCareer(career)
local loaded=Saves.Decode(Saves.Encode(profile),options)
local first=Saves.DecodeCareer(loaded[1],options)
local second=Saves.DecodeCareer(loaded[2],options)
assert(first.reserve==career.reserve and first.credits==career.credits and first.scrap==350000)
assert(not first.active and second.active.Order.Id=='reclaim-gaps')
assert(second.active.Game.material==second.reserve+12 and second.active.Game.manufactured==0)
assert(second.serial==career.serial and not second:Start(WorkOrders.Jobs[1],false))
local failure=assert(second:Settle(true))
local restored=Saves.DecodeCareer(Saves.EncodeCareer(second),options)
assert(restored.failed==second.failed and restored.reserve==failure.EndingReserve and not restored:Settle())
loaded[2]=false
assert(Saves.Decode(Saves.Encode(loaded),options)[1]==profile[1])
assert(not Saves.Decode('BLOCKFORGE PROFILE 2\n-\n-\n-\n',options))
assert(not Saves.Decode('return os.execute("bad")',options))
assert(not Saves.DecodeCareer('1 4 1 0 50 24 0 0 0 0 3 -',options))
assert(not Saves.DecodeCareer('1 4 1 1 50 24 1000000 0 0 0 3 -',options))
assert(not restored:StartTraining() and restored.starterGranted)
return {}
