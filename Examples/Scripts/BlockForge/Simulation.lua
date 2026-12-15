-- Pure simulation: board cells and pieces never contain scene handles.
local Game = {}
Game.__index = Game
function Game.New(c,initial,order,scrap)
    if not order then
        local minimum=c.MinBatch*c.MinSize*c.CellCost
        assert(c.BaseAllowance>=minimum and c.StartingMaterial>=minimum,'Endless starting material and allowance must fund minimum batch')
    end
    local g = setmetatable({c=c,initial=initial or {},order=order,initialScrap=scrap or 0},Game)
    g:Restart()
    return g
end
function Game.ValidateInitial(c,cells)
    local seen={}
    for _,p in ipairs(cells) do
        assert(p[1]==math.floor(p[1]) and p[2]==math.floor(p[2]) and p[1]>=0 and p[1]<c.Width and p[2]>=0 and p[2]<c.Height,'Invalid starting cell')
        local key=p[2]*c.Width+p[1]; assert(not seen[key],'Duplicate starting cell'); seen[key]=true
    end
end
function Game:Restart()
    Game.ValidateInitial(self.c,self.initial)
    self.board={}
    for y=1,self.c.Height do self.board[y]={} end
    for _,p in ipairs(self.initial) do
        assert(p[1] == math.floor(p[1]) and p[2] == math.floor(p[2]) and p[1]>=0 and p[1]<self.c.Width and p[2]>=0 and p[2]<self.c.Height,'Invalid starting cell')
        assert(not self.board[p[2]+1][p[1]+1],'Duplicate starting cell')
        self.board[p[2]+1][p[1]+1]={material=p.material or 'standard',piece=0,waste=p.waste and ('waste-'..(p[2]*self.c.Width+p[1])) or nil}
    end
    self.phase,self.previous,self.material,self.random,self.serial='fabrication',nil,self.c.StartingMaterial,self.c.Seed,0
    self.collection,self.queue,self.active,self.draft={}, {},nil,{}
    self.editing,self.draftColor=nil,1
    self.score,self.lines,self.largest,self.cycles,self.processed,self.manufactured,self.recovered=0,0,0,0,0,0,0
    self.scrap,self.scrapBonuses=self.initialScrap,0
    self.cycleCells,self.gravity,self.award=0,0,{base=0,recovered=0,carry=0,bonus=0}
    self.objective=self.order and Objectives.Inspect(self.board,self.order) or nil
    self.message='BUILD A CONNECTED SHAPE'
    self:CheckSupply()
end
function Game:CheckSupply()
    if self.material < math.max(0,self.c.MinBatch-#self.collection)*self.c.MinSize*self.c.CellCost then
        self.phase=self.order and 'failed' or 'over'; self.message='INSUFFICIENT MATERIAL FOR ANOTHER BATCH'
    end
end
function Game:CheckDraft(cells,index)
    local ok,message,shape=Geometry.Validate(cells,self.c)
    if not ok then return false,message end
    local original=index and self.collection[index]
    if index and not original then return false,'PIECE NOT FOUND' end
    if not index and #self.collection>=self.c.Capacity then return false,'COLLECTION FULL' end
    local cost=#shape*self.c.CellCost
    local delta=cost-(original and original.cost or 0)
    if delta>self.material then return false,'NOT ENOUGH MATERIAL' end
    local missing=self.c.MinBatch-#self.collection-(index and 0 or 1)
    if self.material-delta<math.max(0,missing)*self.c.MinSize*self.c.CellCost then
        return false,'RESERVE MATERIAL FOR MINIMUM BATCH'
    end
    return true,'VALID SHAPE',shape,cost
end
function Game:Add(cells,color)
    if self.phase ~= 'fabrication' or self.editing then return false end
    local ok,message,shape,cost=self:CheckDraft(cells)
    self.message=message
    if not ok then return false end
    color=color or self.draftColor
    if type(color)~='number' or color~=math.floor(color) or color<1 or color>10 then self.message='INVALID COLOR'; return false end
    for _,p in ipairs(shape) do p.color=color end
    self.serial=self.serial+1
    self.collection[#self.collection+1]={id=self.serial,cells=shape,orientation=0,source='manufactured',cost=cost,color=color}
    self.material=self.material-cost; self.manufactured=self.manufactured+cost
    self.message='PIECE ADDED'; return true
end
function Game:Remove(index)
    if self.phase ~= 'fabrication' or self.editing or not self.collection[index] then return false end
    local p=table.remove(self.collection,index)
    self.material=self.material+p.cost; self.manufactured=self.manufactured-p.cost
    self.message='PIECE REFUNDED'; return true
end
-- Drafts are private copies. Editing never removes/refunds the original piece.
function Game:StartEdit(index)
    if self.phase~='fabrication' or self.editing or not self.collection[index] then return false end
    self.editing=index
    self.draft=Geometry.Normalize(self.collection[index].cells)
    self.draftColor=self.collection[index].color or 1
    self.message='EDITING PIECE '..self.collection[index].id
    return true
end
function Game:CancelEdit()
    if self.phase~='fabrication' or not self.editing then return false end
    self.editing=nil; self.draft={}; self.draftColor=1; self.message='EDIT CANCELED'
    return true
end
function Game:SaveEdit()
    if self.phase~='fabrication' or not self.editing then return false end
    local ok,message,shape,cost=self:CheckDraft(self.draft,self.editing)
    self.message=message
    if not ok then return false end
    local original=self.collection[self.editing]
    local delta=cost-original.cost
    for _,p in ipairs(shape) do p.color=self.draftColor end
    self.collection[self.editing]={id=original.id,cells=shape,orientation=original.orientation,
        source=original.source,cost=cost,color=self.draftColor}
    self.material=self.material-delta; self.manufactured=self.manufactured+delta
    self.editing=nil; self.draft={}; self.message='CHANGES SAVED'
    return true
end
function Game:Paint(x,y,occupied)
    if self.phase~='fabrication' or type(x)~='number' or type(y)~='number' or x~=math.floor(x) or y~=math.floor(y)
        or x<0 or y<0 or x>=self.c.Grid or y>=self.c.Grid then return false end
    for i,p in ipairs(self.draft) do
        if p[1]==x and p[2]==y then
            if not occupied then table.remove(self.draft,i); return true end
            return false
        end
    end
    if occupied then self.draft[#self.draft+1]={x,y,color=self.draftColor}; return true end
    return false
end
function Game:SetColor(color)
    if self.phase~='fabrication' or type(color)~='number' or color~=math.floor(color) or color<1 or color>10 then return false end
    self.draftColor=color
    for _,p in ipairs(self.draft) do p.color=color end
    return true
end
function Game:Random(n)
    self.random=(self.random*1664525+1013904223)%4294967296
    return self.random%n+1
end
function Game:Begin()
    if self.phase ~= 'fabrication' or self.editing then return false end
    if #self.collection<self.c.MinBatch then self.message='MAKE MINIMUM BATCH FIRST'; return false end
    self.queue={}
    for _,p in ipairs(self.collection) do self.queue[#self.queue+1]=p end
    if self.c.RandomDelivery then
        for i=#self.queue,2,-1 do local j=self:Random(i); self.queue[i],self.queue[j]=self.queue[j],self.queue[i] end
    end
    self.cycleConsumed=0
    for _,piece in ipairs(self.collection) do self.cycleConsumed=self.cycleConsumed+piece.cost end
    self.collection={}; self.phase='processing'; self.cycleCells=0
    self.message='PROCESSING DELIVERIES'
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
        local recovery,bonus,scrap=Economy.Recover(self.cycleCells,self.c.RecoveryUnits,self.scrap)
        self.scrap=scrap; self.scrapBonuses=self.scrapBonuses+bonus
        local replenishment=self.order and 0 or math.min(self.cycleConsumed,self.c.BaseAllowance)
        local carry=self.material
        self.award={base=replenishment,recovered=recovery,carry=carry,bonus=bonus}
        self.material=carry+replenishment+recovery+bonus
        self.recovered=self.recovered+recovery+bonus; self.cycles=self.cycles+1
        self.phase='fabrication'; self.active=nil; self.draft={}
        self.message='CYCLE COMPLETE'
        if self.order then
            self.objective=Objectives.Inspect(self.board,self.order)
            if self.objective.complete then self.phase='complete'; self.message='PRODUCT PASSED INSPECTION'; return end
        end
        self:CheckSupply(); return
    end
    local p=table.remove(self.queue,1)
    local cells,w,h=Geometry.Normalize(p.cells)
    if not self.c.OriginalOrientation then
        for i=1,self:Random(4)-1 do cells,w,h=Geometry.Rotate(cells,1) end
    end
    self.active={piece=p,cells=cells,x=math.floor((self.c.Width-w)/2),y=self.c.Height-h,rotation=0}
    if not self:Valid(cells,self.active.x,self.active.y) then self.phase=self.order and 'failed' or 'over'; self.message='SPAWN BLOCKED' end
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
    if self.order then self.objective=Objectives.Inspect(self.board,self.order) end
    return cleared
end
function Game:Lock()
    local a=self.active
    for _,p in ipairs(a.cells) do self.board[a.y+p[2]+1][a.x+p[1]+1]={material=p.material,core=p.core,piece=a.piece.id,color=p.color or a.piece.color or 1} end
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
    elseif self.phase=='fabrication' or self.phase=='processing' then self.previous=self.phase; self.phase='paused' end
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
