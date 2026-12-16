-- Exercises the exact simulation modules bundled into the playable game.
local c=configuration()
local square={{1,1},{2,1},{1,2},{2,2}}
local line={{0,0},{1,0},{2,0},{3,0}}
assert(Geometry.Key(square)=='0,0;1,0;0,1;1,1')
assert(Geometry.Validate(square,c))
assert(not Geometry.Validate({{0,0},{1,0},{3,0},{4,0}},c))
assert(not Geometry.Validate({{0,0},{1,0},{1,0},{2,0}},c))
assert(not Geometry.Validate({{-1,0},{0,0},{1,0},{2,0}},c))
assert(not Geometry.Validate({{2,0},{3,0},{4,0},{5,0}},c))
assert(not Geometry.Validate({{0,0}},c))
local varied=configuration({MinSize=1,MaxSize=8,MaxWidth=5,MaxHeight=5})
assert(Geometry.Validate({{0,0}},varied))
assert(Geometry.Validate({{0,0},{1,0},{2,0},{1,1},{1,2}},varied))
local shape={{0,0},{0,1},{0,2},{1,0},{2,0}}
local rotated=Geometry.Rotate(shape,1)
assert(Geometry.Key(rotated)~=Geometry.Key(shape))
assert(Geometry.Key(Geometry.Rotate(rotated,-1))==Geometry.Key(shape))
for i=1,3 do rotated=Geometry.Rotate(rotated,1) end
assert(Geometry.Key(rotated)==Geometry.Key(shape))
local meta=Geometry.Rotate({{0,0,material='iron',core='future'}},1)
assert(meta[1].material=='iron' and meta[1].core=='future')
local g=Game.New(c)
assert(g.phase=='fabrication' and g.material==24)
assert(not g:Begin())
assert(g:Add(square) and g.material==20 and #g.collection==1)
assert(g.collection[1].source=='manufactured' and g.collection[1].orientation==0)
assert(g:Remove(1) and g.material==24 and g.manufactured==0)
assert(not g:Remove(1))
for i=1,6 do assert(g:Add(square)) end
assert(not g:Add(square) and g.material==0)
assert(g:Remove(6) and g.material==4)
assert(g:Begin() and g.phase=='processing')
assert(not g:Add(square) and not g:Remove(1))
assert(not g:Valid(square,-2,0) and not g:Valid(square,0,-2) and not g:Valid(square,9,0))
assert(not g:Valid(square,0,19))
local oldX=g.active.x
assert(g:Move(1,0) and g.active.x==oldX+1)
assert(g:Move(-1,0) and g.active.x==oldX)
assert(not g:Rotate(1)) -- square is geometrically redundant
local first=g.active.piece.id
local order={first}
for _,p in ipairs(g.queue) do order[#order+1]=p.id end
local function ordered()
    local h=Game.New(c); h:Add(square); h:Remove(1)
    for i=1,5 do assert(h:Add(square)) end
    h:Begin()
    local ids={h.active.piece.id}
    for _,p in ipairs(h.queue) do ids[#ids+1]=p.id end
    return table.concat(ids,',')
end
assert(table.concat(order,',')==ordered())
local sequential=Game.New(configuration({RandomDelivery=false}))
for i=1,3 do sequential:Add(square) end
sequential:Begin()
assert(sequential.active.piece.id==1 and sequential.queue[1].id==2)
local before=g.active.y
g:Pause(); g:Tick(100,false); g:Drop()
assert(g.phase=='paused' and g.active.y==before)
g:Pause(); assert(g.phase=='processing')
for i=1,5 do g:Drop() end
assert(g.phase=='fabrication' and g.processed==5 and g.cycles==1 and g.material==16)
local occupied=0
for _,r in ipairs(g.board) do for _ in pairs(r) do occupied=occupied+1 end end
assert(occupied==20)
g:Pause(); assert(g.phase=='paused'); g:Pause(); assert(g.phase=='fabrication')
g:Restart(); assert(g.cycles==0 and g.processed==0 and g.material==24 and g.random==c.Seed)
-- Real lock -> multi-row clear -> allowance, floor recovery and independent carry cap.
local initial={}
for y=0,1 do for x=0,9 do if x~=4 and x~=5 then initial[#initial+1]={x,y} end end end
local h=Game.New(configuration({MinBatch=1,StartingMaterial=30,Carryover=3,Recovery=0.66}),initial)
assert(h:Add(square)); h:Begin(); h:Drop()
assert(h.phase=='fabrication' and h.lines==2 and h.largest==2 and h.recovered==13)
assert(h.material==43 and h.award.base==4 and h.award.carry==26 and h.award.recovered==13)
assert(h.score>=400)
for _,r in ipairs(h.board) do assert(next(r)==nil) end
h:Restart(); assert(h.board[1][1] and h.lines==0)
-- Spawn, starvation and reserve failures have explicit outcomes.
local full={}
for x=0,9 do full[#full+1]={x,19} end
h=Game.New(configuration({MinBatch=1}),full); h:Add(square); h:Begin(); assert(h.phase=='over')
h:Restart(); assert(h.phase=='fabrication')
-- Insufficient Endless startup/allowance is rejected by native negative tests.
h=Game.New(configuration({StartingMaterial=12,MinSize=1,MaxSize=4,MinBatch=12}))
assert(not h:Add(square) and h.material==12)
h=Game.New(configuration({MinBatch=1,StartingMaterial=4}),nil,{Width=10,Height=20,Target={{9,19}}})
h:Add(square); h:Begin(); h:Drop(); assert(h.phase=='failed' and h.message:find('MATERIAL'))
-- Rotation and collision against settled cells use the same generic geometry.
h=Game.New(configuration({MinBatch=1,RandomDelivery=false}))
assert(h:Add(line)); h:Begin()
assert(h:Rotate(1) and h.active.rotation==1)
assert(h:Rotate(-1) and h.active.rotation==0)
while h:Move(-1,0) do end
assert(h.active.x==0 and not h:Move(-1,0))
assert(h:Rotate(1))
h:Drop()
assert(h.board[1][1] and h.board[4][1])
-- Compaction moves surviving rows and preserves cell metadata.
h=Game.New(configuration({MinBatch=1}))
for x=1,10 do h.board[1][x]={material='iron',piece=1} end
h.board[2][3]={material='copper',core='future',piece=9}
assert(h:ClearRows()==1 and h.board[1][3].material=='copper' and h.board[1][3].core=='future')
assert(h.cycleCells==10)
-- Alternate sizes and randomized orientations still obey generic spawn bounds.
h=Game.New(configuration({Width=4,Height=8,MinSize=1,MaxSize=5,MaxWidth=5,MaxHeight=5,MinBatch=1,OriginalOrientation=false}))
assert(h:Add({{0,0},{1,0},{2,0},{3,0},{0,1}})); h:Begin()
assert(h.phase=='processing' or h.phase=='over')
-- Transactional editing: delta accounting, identity, ordering and ownership.
local edit=Game.New(configuration({MinSize=1,MaxSize=8,MaxWidth=5,MaxHeight=5,MinBatch=2,StartingMaterial=12}))
assert(edit:Add(square,3) and edit:Add(line,5))
local firstPiece,secondPiece=edit.collection[1],edit.collection[2]
local material=edit.material
assert(edit:StartEdit(1) and edit.draftColor==3)
assert(edit.draft~=firstPiece.cells and edit.draft[1]~=firstPiece.cells[1])
assert(edit:Paint(0,0,false)); edit:SetColor(7)
assert(firstPiece.cells[1].color==3)
assert(edit:CancelEdit() and edit.collection[1]==firstPiece and edit.material==material)
assert(not edit:CancelEdit() and not edit:SaveEdit())
assert(edit:StartEdit(1)); edit.draft={{0,0},{2,0}}
assert(not edit:SaveEdit() and edit.collection[1]==firstPiece and edit.material==material)
edit.draft={{0,0},{1,0},{2,0},{3,0},{4,0},{0,1},{1,1},{2,1}}
edit.material=0
assert(not edit:SaveEdit() and edit.collection[1]==firstPiece)
edit.material=material
assert(edit:SaveEdit() and edit.material==0 and edit.collection[1].id==firstPiece.id and edit.collection[2]==secondPiece)
assert(edit:StartEdit(1)); edit.draft={{0,0}}; edit:SetColor(10)
assert(edit:SaveEdit() and edit.material==7 and edit.collection[1].cost==1 and edit.collection[1].cells[1].color==10)
assert(not edit:SaveEdit() and edit.material==7)
assert(edit:StartEdit(1) and not edit:Remove(1) and not edit:Begin() and not edit:Add(square))
edit:Pause(); assert(not edit:SaveEdit() and not edit:CancelEdit()); edit:Pause()
assert(edit:CancelEdit() and edit:Remove(1) and edit.material==8)
assert(not edit:SetColor(11) and not edit:SetColor(1.5))
-- Remaining minimum-batch resources remain reserved when editing a partial batch.
edit=Game.New(configuration({MinSize=1,MaxSize=8,MaxWidth=5,MaxHeight=5,MinBatch=3,StartingMaterial=5}))
assert(edit:Add({{0,0}}) and edit:StartEdit(1))
edit.draft=square
assert(not edit:SaveEdit() and edit.material==4 and edit.collection[1].cost==1)
edit:Restart(); assert(not edit.editing and edit.draftColor==1 and #edit.draft==0)
-- Idempotent mouse operations and shared button/collection layout.
assert(edit:Paint(0,0,true) and not edit:Paint(0,0,true) and #edit.draft==1)
assert(not edit:Paint(-1,0,true) and not edit:Paint(8,0,false))
assert(edit:Paint(0,0,false) and not edit:Paint(0,0,false) and #edit.draft==0)
local hit,button=UI.Hit(edit,1,-4,-2.8)
assert(hit=='button' and button.id=='add' and not button.enabled)
assert(UI.Hit(edit,1,40,40)==nil)
assert(UI.Hit(edit,1,nil,nil)==nil)
assert(UI.Hit(edit,1,-5.4,1.1)=='grid')
edit.phase='processing'; assert(UI.Hit(edit,1,-5.4,1.1)==nil)
-- Cosmetic colors follow real rotations, delivery, locking and compaction.
edit=Game.New(configuration({MinBatch=1,RandomDelivery=false}))
assert(edit:Add(line,8)); edit:Begin(); assert(edit.active.piece.color==8)
edit:Rotate(1)
for _,p in ipairs(edit.active.cells) do assert(p.color==8) end
edit:Drop()
local colored=0
for _,r in ipairs(edit.board) do for _,p in pairs(r) do assert(p.color==8); colored=colored+1 end end
assert(colored==4)
for x=1,10 do edit.board[1][x]={color=4,material='standard'} end
edit.board[2][10]={color=9,material='standard',piece=99}
edit:ClearRows(); assert(edit.board[1][10].color==9 and edit.board[1][10].piece==99)
-- Every configured collection slot is selectable without scrolling or undersized geometry.
local capacity=Game.New(configuration({StartingMaterial=100,Capacity=12}))
for i=1,12 do assert(capacity:Add(square,(i-1)%10+1)) end
assert(not capacity:Add(square) and capacity.material==52)
for i=1,12 do
    local r=UI.Tile(i)
    local hit,index=UI.Hit(capacity,1,r.x+r.w/2,r.y+r.h/2)
    assert(hit=='piece' and index==i and r.x+r.w<=17 and r.y>=-6)
end
local original=capacity.collection[12]
assert(capacity:StartEdit(12)); capacity:SetColor(6); assert(capacity:SaveEdit())
assert(capacity.collection[12].id==original.id and capacity.collection[12].color==6)
-- Scrap crosses actual completed production cycles; no mock award path is used.
local function recoveryGame(seed,efficiency)
    return Game.New(configuration({Width=2,Height=4,Grid=1,MinSize=1,MaxSize=1,
        MaxWidth=1,MaxHeight=1,MinBatch=2,Carryover=0,Seed=seed,Recovery=efficiency}))
end
local function recoveryCycle(run,clear)
    assert(run:Add({{0,0}}) and run:Add({{0,0}}) and run:Begin())
    local before=run.scrap
    run:Drop(); assert(run.scrap==before) -- No award until the final delivery settles.
    if clear then assert(run:Move(1,0)) end
    run:Drop(); assert(run.phase=='fabrication')
end
local scrapGame=recoveryGame(21,0.6)
for cycle=1,10 do
    recoveryCycle(scrapGame,true)
    local extra=cycle%5==0 and 1 or 0
    assert(scrapGame.award.recovered==1 and scrapGame.award.bonus==extra)
    assert(UI.ScrapLabel(scrapGame)==(extra==1 and 'SCRAP BONUS 1' or 'SCRAP SAVED'))
    assert(scrapGame.material==24+scrapGame.recovered and scrapGame.award.carry>=22)
    assert(scrapGame.scrap==(cycle%5)*200000 and scrapGame.scrap<RecoveryScale)
    assert(scrapGame.recovered==cycle+math.floor(cycle/5))
end
assert(scrapGame.scrapBonuses==2)
recoveryCycle(scrapGame,true); assert(scrapGame.scrap==200000)
local retained=scrapGame.scrap
scrapGame:Pause(); scrapGame:Tick(100,false)
assert(scrapGame.scrap==retained and UI.Controls(scrapGame)=='P RESUME  R RESTART')
assert(UI.IsFabrication(scrapGame))
for _,b in ipairs(UI.Buttons(scrapGame,1)) do assert(not b.enabled) end
scrapGame:Pause(); recoveryCycle(scrapGame,false)
assert(scrapGame.scrap==retained and scrapGame.award.recovered==0 and scrapGame.award.bonus==0)
scrapGame:Restart()
assert(scrapGame.scrap==0 and scrapGame.scrapBonuses==0 and scrapGame.recovered==0 and scrapGame.award.bonus==0)
assert(scrapGame.material==24 and scrapGame.random==21 and UI.ScrapLabel(scrapGame)=='')
local function economyTrace(seed)
    local run=recoveryGame(seed,0.7)
    local trace={}
    for cycle=1,15 do
        recoveryCycle(run,true)
        trace[#trace+1]=table.concat({run.material,run.recovered,run.scrap,run.award.bonus,run.random},',')
    end
    assert(run.recovered==21 and run.scrap==0 and run.scrapBonuses==6)
    return table.concat(trace,';')
end
assert(economyTrace(99)==economyTrace(99))
for _,efficiency in ipairs({0,1}) do
    local run=recoveryGame(1,efficiency)
    for cycle=1,3 do recoveryCycle(run,true) end
    assert(run.recovered==6*efficiency and run.scrap==0 and run.scrapBonuses==0)
end
local precision=recoveryGame(1,0.1234567)
assert(precision.c.RecoveryUnits==123457)
recoveryCycle(precision,true)
assert(precision.scrap==246914 and precision.award.recovered==0)
-- Functional zones and full inventory remain separate from the footer and controls.
local zones=UI.Zones()
local function overlaps(a,b)
    return a.x<b.x+b.w and b.x<a.x+a.w and a.y<b.y+b.h and b.y<a.y+a.h
end
for _,name in ipairs({'board','workstation','inventory'}) do assert(not overlaps(zones[name],zones.footer)) end
assert(not overlaps(zones.workstation,zones.inventory) and not overlaps(zones.board,zones.workstation))
for i=1,12 do
    local r=UI.Tile(i)
    assert(r.x>=zones.inventory.x and r.y>=zones.inventory.y and r.x+r.w<=zones.inventory.x+zones.inventory.w and r.y+r.h<=zones.inventory.y+zones.inventory.h)
end
assert(UI.Controls(precision):find('LEFT PLACE'))
assert(#UI.Controls(precision)*0.48*0.68<=22.4)
precision:Add({{0,0}}); precision:Add({{0,0}}); precision:Begin()
assert(not UI.IsFabrication(precision) and UI.Controls(precision):find('SPACE DROP'))
assert(#UI.Controls(precision)*0.48*0.68<=22.4)
assert(UI.Economy(precision):find('REFILL') and UI.Economy(precision):find('UNSPENT'))
local step,frame=UI.Preview(10,20,3,-5,10)
assert(step==0.5 and #frame==4)
assert(frame[1].y+frame[1].h<=-5 and frame[2].y==5)
assert(frame[3].x+frame[3].w<=3 and frame[4].x==8)
assert(Font.Width('WWW',1)>Font.Width('iii',1))
assert(math.abs(Font.Width('Hello, world!',2)-2*Font.Width('Hello, world!',1))<0.00001)
local wrapped=Font.Wrap('Wide words wrap correctly',6,1)
assert(#wrapped>1 and table.concat(wrapped,' ')=='Wide words wrap correctly')
for _,line in ipairs(wrapped) do assert(Font.Width(line,1)<=6) end
local career=Career.New(configuration())
career.trainingComplete=true
local app={screen='terminal',career=career,offer=3}
for i,button in ipairs(UI.AppButtons(app)) do
    assert(button.x>=-18 and button.x+button.w<=18 and button.y>=-11.5 and button.y+button.h<=11.5)
    assert(UI.HitApp(app,button.x+button.w/2,button.y+button.h/2).id==button.id)
    if button.id=='select3' then assert(button.selected and button.enabled) end
    if button.id=='accept' then assert(not button.enabled) end
end
assert(not career.active)
return {OnCreate=function(self) self:SetName('BlockForge simulation passed') end}
