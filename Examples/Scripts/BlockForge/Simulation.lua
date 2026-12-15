-- Pure simulation: board cells and pieces never contain scene handles.
local Game = {}
Game.__index = Game
function Game.New(c,initial)
    local g = setmetatable({c=c,initial=initial or {}},Game)
    g:Restart()
    return g
end
function Game:Restart()
    self.board={}
    for y=1,self.c.Height do self.board[y]={} end
    for _,p in ipairs(self.initial) do
        assert(p[1] == math.floor(p[1]) and p[2] == math.floor(p[2]) and p[1]>=0 and p[1]<self.c.Width and p[2]>=0 and p[2]<self.c.Height,'Invalid starting cell')
        assert(not self.board[p[2]+1][p[1]+1],'Duplicate starting cell')
        self.board[p[2]+1][p[1]+1]={material='standard',piece=0}
    end
    self.phase,self.previous,self.material,self.random,self.serial='fabrication',nil,self.c.StartingMaterial,self.c.Seed,0
    self.collection,self.queue,self.active,self.draft={}, {},nil,{}
    self.score,self.lines,self.largest,self.cycles,self.processed,self.manufactured,self.recovered=0,0,0,0,0,0,0
    self.cycleCells,self.gravity,self.award=0,0,{base=0,recovered=0,carry=0}
    self.message='BUILD A CONNECTED SHAPE'
    self:CheckSupply()
end
function Game:CheckSupply()
    if self.material < math.max(0,self.c.MinBatch-#self.collection)*self.c.MinSize*self.c.CellCost then
        self.phase='over'; self.message='INSUFFICIENT SUPPLY - R RESTART'
    end
end
function Game:Add(cells)
    if self.phase ~= 'fabrication' then return false end
    local ok,message,shape=Geometry.Validate(cells,self.c)
    self.message=message
    if not ok then return false end
    local cost=#shape*self.c.CellCost
    if cost>self.material then self.message='NOT ENOUGH MATERIAL'; return false end
    if #self.collection >= 12 then self.message='COLLECTION FULL'; return false end
    -- Preserve enough material to finish a minimum batch; avoid optional overspending traps.
    if self.material-cost < math.max(0,self.c.MinBatch-#self.collection-1)*self.c.MinSize*self.c.CellCost then
        self.message='RESERVE MATERIAL FOR MINIMUM BATCH'; return false
    end
    self.serial=self.serial+1
    self.collection[#self.collection+1]={id=self.serial,cells=shape,orientation=0,source='manufactured',cost=cost}
    self.material=self.material-cost; self.manufactured=self.manufactured+cost
    self.message='PIECE ADDED'; return true
end
function Game:Remove(index)
    if self.phase ~= 'fabrication' or not self.collection[index] then return false end
    local p=table.remove(self.collection,index)
    self.material=self.material+p.cost; self.manufactured=self.manufactured-p.cost
    self.message='PIECE REFUNDED'; return true
end
function Game:Random(n)
    self.random=(self.random*1664525+1013904223)%4294967296
    return self.random%n+1
end
function Game:Begin()
    if self.phase ~= 'fabrication' then return false end
    if #self.collection<self.c.MinBatch then self.message='MAKE MINIMUM BATCH FIRST'; return false end
    self.queue={}
    for _,p in ipairs(self.collection) do self.queue[#self.queue+1]=p end
    if self.c.RandomDelivery then
        for i=#self.queue,2,-1 do local j=self:Random(i); self.queue[i],self.queue[j]=self.queue[j],self.queue[i] end
    end
    self.collection={}; self.phase='processing'; self.cycleCells=0
    self:Spawn(); return true
end
function Game:Valid(cells,x,y)
    for _,p in ipairs(cells) do
        local cx,cy=x+p[1],y+p[2]
        if cx<0 or cx>=self.c.Width or cy<0 or cy>=self.c.Height or self.board[cy+1][cx+1] then return false end
    end
    return true
end
function Game:Spawn()
    self.gravity=0
    if #self.queue==0 then
        local recovery=math.floor(self.cycleCells*self.c.Recovery)
        local carry=math.min(self.material,self.c.Carryover)
        self.award={base=self.c.BaseAllowance,recovered=recovery,carry=carry}
        self.material=self.c.BaseAllowance+recovery+carry
        self.recovered=self.recovered+recovery; self.cycles=self.cycles+1
        self.phase='fabrication'; self.active=nil; self.draft={}
        self.message='CYCLE COMPLETE'; self:CheckSupply(); return
    end
    local p=table.remove(self.queue,1)
    local cells,w,h=Geometry.Normalize(p.cells)
    if not self.c.OriginalOrientation then
        for i=1,self:Random(4)-1 do cells,w,h=Geometry.Rotate(cells,1) end
    end
    self.active={piece=p,cells=cells,x=math.floor((self.c.Width-w)/2),y=self.c.Height-h,rotation=0}
    if not self:Valid(cells,self.active.x,self.active.y) then self.phase='over'; self.message='SPAWN BLOCKED - R RESTART' end
end
function Game:Move(dx,dy)
    if self.phase~='processing' then return false end
    local a=self.active
    if not self:Valid(a.cells,a.x+dx,a.y+dy) then return false end
    a.x,a.y=a.x+dx,a.y+dy; return true
end
function Game:Rotate(turn)
    if self.phase~='processing' then return false end
    local a=self.active
    local cells,newWidth,newHeight=Geometry.Rotate(a.cells,turn)
    local _,oldWidth,oldHeight=Geometry.Normalize(a.cells)
    if Geometry.Key(cells)==Geometry.Key(a.cells) then return false end
    -- Extent-derived kicks allow tall custom shapes to turn at the ceiling
    -- and wide shapes at a side wall without tetromino-specific assumptions.
    for _,k in ipairs({{0,0},{0,oldHeight-newHeight},{oldWidth-newWidth,0},
                        {-1,0},{1,0},{-2,0},{2,0},{0,1},{0,2},{0,-1}}) do
        if self:Valid(cells,a.x+k[1],a.y+k[2]) then
            a.cells,a.x,a.y,a.rotation=cells,a.x+k[1],a.y+k[2],(a.rotation+turn)%4; return true
        end
    end
    return false
end
function Game:ClearRows()
    local rows,cleared={},0
    for y=1,self.c.Height do
        local full=true
        for x=1,self.c.Width do if not self.board[y][x] then full=false end end
        if full then cleared=cleared+1 else rows[#rows+1]=self.board[y] end
    end
    while #rows<self.c.Height do rows[#rows+1]={} end
    self.board=rows; self.lines=self.lines+cleared; self.largest=math.max(self.largest,cleared)
    self.cycleCells=self.cycleCells+cleared*self.c.Width
    self.score=self.score+100*cleared*cleared
    return cleared
end
function Game:Lock()
    local a=self.active
    for _,p in ipairs(a.cells) do self.board[a.y+p[2]+1][a.x+p[1]+1]={material=p.material,core=p.core,piece=a.piece.id} end
    self.processed=self.processed+1; self.active=nil
    self:ClearRows(); self:Spawn()
end
function Game:Drop()
    if self.phase~='processing' then return end
    while self:Move(0,-1) do self.score=self.score+2 end
    self:Lock()
end
function Game:Pause()
    if self.phase=='paused' then self.phase=self.previous
    elseif self.phase~='over' then self.previous=self.phase; self.phase='paused' end
end
function Game:Tick(dt,soft)
    if self.phase~='processing' then return false end
    self.gravity=self.gravity+dt
    if self.gravity >= (soft and 0.05 or self.c.FallSeconds) then
        self.gravity=0
        if not self:Move(0,-1) then self:Lock() end
        return true
    end
    return false
end
