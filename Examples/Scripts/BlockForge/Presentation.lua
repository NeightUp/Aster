-- Rendering owns only pooled scene entities. All hit rectangles live in Layout.lua.
local View={}
View.__index=View
function View.New() return setmetatable({pool={},used=0},View) end
function View:Item(name,mesh,x,y,w,h,z)
    self.used=self.used+1
    local item=self.pool[self.used]
    if not item then item={entity=Aster.CreateEntity(name)}; self.pool[self.used]=item end
    local e=item.entity
    if item.name~=name then e:SetName(name); item.name=name end
    if item.mesh~=mesh then e:SetMeshRenderer('Assets/BlockForge.gltf',mesh); item.mesh=mesh end
    z=z or 0
    if item.x~=x or item.y~=y or item.z~=z then e:SetPosition(x,y,z); item.x,item.y,item.z=x,y,z end
    h=h or w
    if item.w~=w or item.h~=h then e:SetScale(w,h,1); item.w,item.h=w,h end
end
function View:Rect(name,mesh,r,z)
    self:Item(name,mesh,r.x+r.w/2,r.y+r.h/2,r.w,r.h,z)
end
function View:Text(text,x,y,s)
    for i=1,#text do
        local n=string.find('0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ',text:sub(i,i),1,true)
        if n then self:Item('BlockForge text '..text:sub(i,i),UI.TextBase+n-1,x+(i-1)*0.48*s,y,s,s,0.35) end
    end
end
function View:Shape(piece,x,y,size,name)
    local cells,w,h=Geometry.Normalize(piece.cells)
    local scale=size/math.max(w,h)
    for _,p in ipairs(cells) do
        self:Item(name,(p.color or piece.color or 1)-1,x+(p[1]+0.5)*scale,y+(p[2]+0.5)*scale,scale,scale,0.12)
    end
end
function View:Render(g,cursorX,cursorY,selected,mouseX,mouseY)
    self.used=0
    local c=g.c
    local boardScale=math.min(1,10/c.Width,20/c.Height)
    local function block(x,y,mesh,name,z)
        self:Item(name,mesh,-17+(x+0.5)*boardScale,-10+(y+0.5)*boardScale,boardScale,boardScale,z)
    end
    for y=0,c.Height-1 do for x=0,c.Width-1 do
        local cell=g.board[y+1][x+1]
        block(x,y,cell and (cell.color or 1)-1 or UI.Empty,'BlockForge cell '..x..' '..y,-0.2)
    end end
    if g.active and (g.phase=='processing' or g.phase=='paused') then
        local a=g.active
        local landing=a.y
        while g:Valid(a.cells,a.x,landing-1) do landing=landing-1 end
        for _,p in ipairs(a.cells) do
            if landing~=a.y then block(a.x+p[1],landing+p[2],UI.Ghost,'BlockForge ghost',0) end
            block(a.x+p[1],a.y+p[2],(p.color or a.piece.color or 1)-1,'BlockForge active',0.1)
        end
    end
    self:Text('BLOCKFORGE',-17,10.7,1.1)
    self:Text(string.upper(g.phase),-5.5,10.7,1.1)
    self:Text('MATERIAL '..g.material,-5.5,9.3,0.95)
    self:Text('SCORE '..g.score..'  LINES '..g.lines,3,9.3,0.9)
    if g.phase=='fabrication' or (g.phase=='paused' and g.previous=='fabrication') then
        self:Text('COST '..#g.draft*c.CellCost,-5.5,8.4,0.85)
        self:Text('BATCH '..#g.collection..' OF '..c.MinBatch,3,8.4,0.85)
        local gx,gy,step=UI.Grid(c)
        for y=0,c.Grid-1 do for x=0,c.Grid-1 do
            local occupied=false
            for _,p in ipairs(g.draft) do if p[1]==x and p[2]==y then occupied=true end end
            self:Item('BlockForge fabrication '..x..' '..y,occupied and g.draftColor-1 or UI.Empty,
                gx+(x+0.5)*step,gy+(y+0.5)*step,step*0.95,step*0.95,0.05)
        end end
        local hover,hx,hy=UI.Hit(g,selected,mouseX,mouseY)
        if hover=='grid' then cursorX,cursorY=hx,hy end
        self:Item('BlockForge cursor',UI.Highlight,gx+(cursorX+0.5)*step,gy+(cursorY+0.5)*step,step,step,0.2)
        local valid,message=g:CheckDraft(g.draft,g.editing)
        self:Text(valid and 'VALID SHAPE' or 'INVALID SHAPE',-5.5,0,0.8)
        self:Text('COLOR',-5.5,-0.6,0.7)
        for i=1,10 do
            self:Rect('BlockForge color '..i,i-1,{x=-5.5+(i-1)*0.7,y=-1.4,w=0.64,h=0.65},0.05)
            if g.draftColor==i then self:Rect('BlockForge selected color',UI.Highlight,{x=-5.5+(i-1)*0.7,y=-1.4,w=0.64,h=0.65},0.2) end
        end
        for _,b in ipairs(UI.Buttons(g,selected)) do
            self:Rect('BlockForge button '..b.id,b.enabled and UI.Button or UI.Disabled,b,0)
            local scale=math.min(0.86,(b.w-0.5)/(#b.label*0.48))
            self:Text(b.label,b.x+0.25,b.y+0.4,scale)
        end
        self:Text(g.editing and 'EDIT DRAFT - ORIGINAL RETAINED' or 'MANUFACTURED - CLICK TO SELECT',3,5.8,0.8)
        for i,piece in ipairs(g.collection) do
            local r=UI.Tile(i)
            self:Rect('BlockForge tile '..i,UI.Panel,r,-0.1)
            if i==selected then self:Rect('BlockForge selected piece',UI.Highlight,r,0.2) end
            self:Text('ID '..piece.id,r.x+0.2,r.y+2.6,0.75)
            self:Shape(piece,r.x+0.25,r.y+0.15,2.2,'BlockForge manufactured '..piece.id)
        end
        self:Text('LEFT PLACE  RIGHT REMOVE',-5.5,-9.4,0.8)
    else
        self:Text('CURRENT',-4,7.2,1.1)
        self:Text('NEXT',8,7.2,1.1)
        if g.active then self:Shape({cells=g.active.cells,color=g.active.piece.color},-4,0.5,5,'BlockForge current preview') end
        if g.queue[1] then self:Shape(g.queue[1],8,0.5,5,'BlockForge next') end
        self:Text('ARROWS OR AD MOVE   DOWN SOFT DROP',-5.5,-2.5,0.95)
        self:Text('X OR UP ROTATE   Z REVERSE',-5.5,-4,0.95)
        self:Text('SPACE HARD DROP',-5.5,-5.5,1)
        self:Text('P PAUSE   R RESTART',-5.5,-7,0.95)
    end
    self:Text('CYCLE '..g.cycles..'  BASE '..g.award.base..'  RECOVER '..g.award.recovered..'  CARRY '..g.award.carry,3,-7.5,0.8)
    self:Text('P PAUSE  R RESTART',3,-8.7,0.8)
    self:Text(g.message,-5.5,-10.6,0.8)
    for i=self.used+1,#self.pool do
        local item=self.pool[i]
        if item.mesh then item.entity:RemoveMeshRenderer(); item.mesh=nil end
    end
end
function View:Destroy()
    for _,item in ipairs(self.pool) do if item.entity:IsAlive() then item.entity:Destroy() end end
    self.pool={}
end
