-- Scene adapter. Pools are reused; the simulation remains independent of entities.
local View = {}
View.__index=View
function View.New()
    return setmetatable({pool={},used=0},View)
end
function View:Item(name,mesh,x,y,s,z)
    self.used=self.used+1
    local item=self.pool[self.used]
    if not item then item={entity=Aster.CreateEntity(name)}; self.pool[self.used]=item end
    local e=item.entity
    if item.name~=name then e:SetName(name); item.name=name end
    if item.mesh~=mesh then e:SetMeshRenderer('Assets/BlockForge.gltf',mesh); item.mesh=mesh end
    z=z or 0
    if item.x~=x or item.y~=y or item.z~=z then e:SetPosition(x,y,z); item.x,item.y,item.z=x,y,z end
    if item.scale~=s then e:SetScale(s,s,s); item.scale=s end
end
function View:Text(text,x,y,s)
    s=math.max(0.6,s)
    for i=1,#text do
        local ch=text:sub(i,i)
        local n=string.find('0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ',ch,1,true)
        if n then self:Item('BlockForge text '..ch,2+n,x+(i-1)*0.48*s,y,s,0.8) end
    end
end
function View:Render(g,cursorX,cursorY,selected)
    self.used=0
    local c=g.c
    local scale=math.min(1,10/c.Width,20/c.Height)
    local function block(x,y,mesh,name,z)
        self:Item(name or 'BlockForge board',mesh,-8+(x+0.5)*scale,-10+(y+0.5)*scale,scale,z or -0.2)
    end
    for y=0,c.Height-1 do for x=0,c.Width-1 do
        block(x,y,g.board[y+1][x+1] and 0 or 2,'BlockForge cell '..x..' '..y)
    end end
    if g.active and (g.phase=='processing' or g.phase=='paused') then
        local a=g.active
        local landing=a.y
        while g:Valid(a.cells,a.x,landing-1) do landing=landing-1 end
        for _,p in ipairs(a.cells) do
            if g.phase~='over' then block(a.x+p[1],landing+p[2],1,'BlockForge ghost',0) end
            block(a.x+p[1],a.y+p[2],0,'BlockForge active',0.1)
        end
    end
    self:Text('BLOCKFORGE',-8,11,1.2)
    self:Text(string.upper(g.phase),4,11,1)
    self:Text('MATERIAL '..g.material,4,9.8,0.7)
    self:Text('SCORE '..g.score..' LINES '..g.lines,4,8.9,0.55)
    self:Text('BATCH '..#g.collection..' MIN '..c.MinBatch,4,8,0.6)
    local valid,message=Geometry.Validate(g.draft,c)
    self:Text('COST '..#g.draft*c.CellCost,4,7,0.6)
    self:Text(valid and 'VALID SHAPE' or message,4,6.2,0.45)
    local gridScale=math.min(0.8,4/c.Grid)
    for y=0,c.Grid-1 do for x=0,c.Grid-1 do
        local occupied=false
        for _,p in ipairs(g.draft) do if p[1]==x and p[2]==y then occupied=true end end
        self:Item('BlockForge fabrication '..x..' '..y,occupied and 0 or 2,4+x*gridScale,1.7+y*gridScale,gridScale*0.9)
    end end
    if g.phase=='fabrication' then self:Item('BlockForge cursor',1,4+cursorX*gridScale,1.7+cursorY*gridScale,gridScale,0.6) end
    self:Text('COLLECTION TAB SELECT BACKSPACE REFUND',4,0.6,0.32)
    for i,piece in ipairs(g.collection) do
        local x=4+((i-1)%6)*1.4
        local y=-0.8-math.floor((i-1)/6)*1.8
        self:Text((i==selected and 'S' or '')..i,x,y+0.8,0.35)
        for _,p in ipairs(piece.cells) do self:Item('BlockForge manufactured '..piece.id,0,x+p[1]*0.22,y+p[2]*0.22,0.21) end
    end
    self:Text('NEXT',4,-4,0.6)
    if g.queue[1] then
        for _,p in ipairs(g.queue[1].cells) do self:Item('BlockForge next',0,7+p[1]*0.35,-4+p[2]*0.35,0.33) end
    end
    self:Text('BASE '..g.award.base..' RECOVER '..g.award.recovered..' CARRY '..g.award.carry,4,-5,0.4)
    self:Text('MADE '..g.manufactured..' RECOVERED '..g.recovered,4,-5.8,0.4)
    self:Text('PROCESSED '..g.processed..' CYCLES '..g.cycles..' BEST '..g.largest,4,-6.6,0.38)
    self:Text(g.message,4,-7.4,0.37)
    self:Text('GRID ARROWS SPACE TOGGLE ENTER ADD',4,-8.2,0.37)
    self:Text('C CLEAR F PROCESS P PAUSE R RESTART',4,-9,0.37)
    self:Text('PROCESS ARROWS ZX ROTATE SPACE DROP',4,-9.8,0.37)
    for i=self.used+1,#self.pool do
        local item=self.pool[i]
        if item.mesh then item.entity:RemoveMeshRenderer(); item.mesh=nil end
    end
end
function View:Destroy()
    for _,item in ipairs(self.pool) do if item.entity:IsAlive() then item.entity:Destroy() end end
    self.pool={}
end
