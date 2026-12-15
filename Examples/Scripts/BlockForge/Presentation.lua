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
function View:Text(text,x,y,s,z)
    for i=1,#text do
        local n=string.find('0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ',text:sub(i,i),1,true)
        if n then self:Item('BlockForge text '..text:sub(i,i),UI.TextBase+n-1,x+(i-1)*0.48*s,y,s,s,z or 0.35) end
    end
end
function View:Shape(piece,x,y,size,name)
    local cells,w,h=Geometry.Normalize(piece.cells)
    local scale=size/math.max(w,h)
    for _,p in ipairs(cells) do
        self:Item(name,(p.color or piece.color or 1)-1,x+(p[1]+0.5)*scale,y+(p[2]+0.5)*scale,scale,scale,0.12)
    end
end
function View:Render(g,cursorX,cursorY,selected,mouseX,mouseY,app)
    self.used=0
    local c=g.c
    local zones=UI.Zones()
    self:Rect('BlockForge board panel',UI.Panel,zones.board,-0.6)
    if UI.IsFabrication(g) then
        self:Rect('BlockForge workstation panel',UI.Panel,zones.workstation,-0.6)
        self:Rect('BlockForge inventory panel',UI.Panel,zones.inventory,-0.6)
    else
        self:Rect('BlockForge current panel',UI.Panel,zones.current,-0.6)
        self:Rect('BlockForge next panel',UI.Panel,zones.next,-0.6)
    end
    self:Rect('BlockForge economy panel',UI.Panel,zones.footer,-0.6)
    local boardScale=math.min(1,10/c.Width,20/c.Height)
    local function block(x,y,mesh,name,z)
        self:Item(name,mesh,-17+(x+0.5)*boardScale,-10+(y+0.5)*boardScale,boardScale,boardScale,z)
    end
    for y=0,c.Height-1 do for x=0,c.Width-1 do
        local cell=g.board[y+1][x+1]
        block(x,y,cell and (cell.color or 1)-1 or UI.Empty,'BlockForge cell '..x..' '..y,-0.2)
    end end
    if g.order then
        local targets={}
        for _,p in ipairs(g.order.Target) do targets[p[2]*c.Width+p[1]]=true end
        for y=0,c.Height-1 do for x=0,c.Width-1 do
            local cell=g.board[y+1][x+1]
            if app and app.overlay then
                if targets[y*c.Width+x] then block(x,y,cell and UI.Correct or UI.Missing,'BlockForge blueprint overlay',0)
                elseif cell then block(x,y,UI.Unwanted,'BlockForge unwanted overlay',0) end
            end
            if cell and cell.waste then
                self:Rect('BlockForge waste marker backing',UI.Panel,
                    {x=-17+(x+0.15)*boardScale,y=-10+(y+0.1)*boardScale,w=0.7*boardScale,h=0.8*boardScale},0.03)
                self:Text('W',-17+(x+0.25)*boardScale,-10+(y+0.2)*boardScale,boardScale,0.04)
            end
        end end
    end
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
    if UI.IsFabrication(g) then
        if not g.order then self:Text('SCORE '..g.score..'  LINES '..g.lines,-17,-10.9,0.7) end
        self:Text('MATERIAL '..g.material,-5.5,9.3,1.05)
        if not g.order then self:Text('INVENTORY',3,9.15,1.1) end
        self:Text('COST '..#g.draft*c.CellCost,-5.5,8.4,0.85)
        self:Text('BATCH '..#g.collection..' OF '..c.MinBatch,3,g.order and 3.4 or 8.4,0.85)
        local gx,gy,step=UI.Grid(c)
        for y=0,c.Grid-1 do for x=0,c.Grid-1 do
            local occupied=false
            for _,p in ipairs(g.draft) do if p[1]==x and p[2]==y then occupied=true end end
            self:Item('BlockForge fabrication '..x..' '..y,occupied and g.draftColor-1 or UI.Empty,
                gx+(x+0.5)*step,gy+(y+0.5)*step,step*0.95,step*0.95,0.05)
        end end
        local hover,hx,hy=UI.Hit(g,selected,mouseX,mouseY,app)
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
        local chosen=g.collection[selected]
        self:Text(chosen and ((g.editing and 'EDITING ID ' or 'SELECTED ID ')..chosen.id) or 'MANUFACTURED PIECES',3,g.order and -5.8 or 5.8,0.75)
        for i,piece in ipairs(g.collection) do
            local r=UI.Tile(i,g)
            self:Rect('BlockForge tile '..i,UI.Panel,r,-0.1)
            if i==selected then self:Rect('BlockForge selected piece',UI.Highlight,r,0.2) end
            self:Text('ID '..piece.id,r.x+0.2,r.y+r.h-0.65,0.7)
            self:Shape(piece,r.x+0.25,r.y+0.15,g.order and 1.65 or 2.2,'BlockForge manufactured '..piece.id)
        end
        if #g.collection==0 and not g.order then
            self:Text('BUILD PIECES TO FILL INVENTORY',3,3.6,0.75)
            self:Text('CLICK A TILE TO SELECT',3,2.5,0.75)
        end
        self:Text(c.RandomDelivery and 'DELIVERY RANDOMIZED' or 'DELIVERY AS BUILT',3,g.order and -8.2 or -6.8,0.75)
        if not g.order then self:Text(g.editing and 'ORIGINAL RETAINED UNTIL SAVE' or 'SELECT THEN EDIT OR REMOVE',3,-7.8,0.72) end
    else
        self:Text('CURRENT',-5.5,9.3,1.1)
        self:Text('NEXT',6,g.order and 2.4 or 9.3,1.1)
        if g.order then
            self:Text('SCORE '..g.score,-5.5,7.8,0.85)
            self:Text('LINES '..g.lines,-5.5,6.8,0.85)
        else self:Text('SCORE '..g.score..'  LINES '..g.lines,-5.5,7.8,1) end
        if g.active then self:Shape({cells=g.active.cells,color=g.active.piece.color},-4,0.5,5,'BlockForge current preview') end
        if g.queue[1] then self:Shape(g.queue[1],8,g.order and -3.5 or 0.5,g.order and 4 or 5,'BlockForge next')
        else self:Text('FINAL DELIVERY',6.2,g.order and 0 or 4,0.85) end
        self:Text('DELIVERIES LEFT '..#g.queue,6,g.order and -5.3 or -2,0.75)
        self:Text('MATERIAL '..g.material,-5.5,-5.8,0.85)
        self:Text('RECOVERY AWARDED AT CYCLE END',-5.5,-7,0.75)
    end
    self:Text(UI.Controls(g),-5.5,-8.95,0.68)
    self:Text(UI.Economy(g),-5.5,-9.95,0.75)
    if g.award.bonus>0 then
        self:Rect('BlockForge scrap bonus panel',UI.Button,{x=10.7,y=-10.1,w=6.2,h=0.75},-0.1)
        self:Rect('BlockForge scrap bonus highlight',UI.Highlight,{x=10.7,y=-10.1,w=6.2,h=0.75},0.2)
    end
    self:Text(UI.ScrapLabel(g),11,-9.9,0.68)
    self:Text('STATUS '..g.message,-5.5,-10.9,0.72)
    if g.order then self:Blueprint(g,app) end
    if app then self:Buttons(UI.AppButtons(app)) end
    if g.phase=='paused' or g.phase=='over' then
        self:Rect('BlockForge pause backdrop',UI.Panel,{x=-17,y=-1.5,w=10,h=3},0.6)
        self:Rect('BlockForge pause border',UI.Highlight,{x=-17,y=-1.5,w=10,h=3},0.7)
        self:Text(g.phase=='paused' and 'PAUSED' or 'GAME OVER',-15.5,0.2,1.15,0.8)
        self:Text(g.phase=='paused' and 'P TO RESUME' or 'R TO RESTART',-15.5,-0.9,0.8,0.8)
    end
    for i=self.used+1,#self.pool do
        local item=self.pool[i]
        if item.mesh then item.entity:RemoveMeshRenderer(); item.mesh=nil end
    end
end
function View:Destroy()
    for _,item in ipairs(self.pool) do if item.entity:IsAlive() then item.entity:Destroy() end end
    self.pool={}
end
