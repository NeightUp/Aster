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
assert(h.material==28 and h.award.base==12 and h.award.carry==3 and h.award.recovered==13)
assert(h.score>=400)
for _,r in ipairs(h.board) do assert(next(r)==nil) end
h:Restart(); assert(h.board[1][1] and h.lines==0)
-- Spawn, starvation and reserve failures have explicit outcomes.
local full={}
for x=0,9 do full[#full+1]={x,19} end
h=Game.New(configuration({MinBatch=1}),full); h:Add(square); h:Begin(); assert(h.phase=='over')
h:Restart(); assert(h.phase=='fabrication')
h=Game.New(configuration({StartingMaterial=0})); assert(h.phase=='over')
h=Game.New(configuration({StartingMaterial=12,MinSize=1,MaxSize=4,MinBatch=12}))
assert(not h:Add(square) and h.material==12)
h=Game.New(configuration({MinBatch=1,BaseAllowance=0,Carryover=0}))
h:Add(square); h:Begin(); h:Drop(); assert(h.phase=='over' and h.message:find('SUPPLY'))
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
return {OnCreate=function(self) self:SetName('BlockForge simulation passed') end}
