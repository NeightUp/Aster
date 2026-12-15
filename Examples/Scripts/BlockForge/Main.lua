local game,view,controller,camera,cursorX,cursorY,selected,direction,repeatTime,repeating,mouseX,mouseY,keyboardMode
local function pressed(key) return Aster.Input.WasKeyPressed(key) end
local function down(key) return Aster.Input.IsKeyDown(key) end
local function render()
    selected=math.max(1,math.min(selected,#game.collection))
    view:Render(game,cursorX,cursorY,selected,not keyboardMode and mouseX or nil,not keyboardMode and mouseY or nil)
    local a=game.active
    local queue={}
    for _,p in ipairs(game.queue) do queue[#queue+1]=p.id end
    controller:SetName(string.format('BlockForge phase=%s material=%d batch=%d processed=%d lines=%d score=%d cycles=%d recovered=%d largest=%d x=%d y=%d rotation=%d queue=%s seed=%d selected=%d editing=%d color=%d draft=%d scrap=%d bonus=%d',
        game.phase,game.material,#game.collection,game.processed,game.lines,game.score,game.cycles,game.recovered,game.largest,
        a and a.x or 0,a and a.y or 0,a and a.rotation or 0,table.concat(queue,','),game.c.Seed,selected,game.editing or 0,game.draftColor,#game.draft,game.scrap,game.award.bonus))
end
local function resetInput()
    cursorX,cursorY,selected,direction,repeatTime,repeating=0,0,1,0,0,false
    mouseX,mouseY=nil,nil; keyboardMode=false
end
local function point(button)
    local ox,oy,oz,dx,dy,dz
    if button then ox,oy,oz,dx,dy,dz=Aster.Input.GetMousePressRay(button)
    else ox,oy,oz,dx,dy,dz=Aster.Input.GetCursorRay() end
    if not ox or math.abs(dz)<0.000001 then return nil end
    local distance=-oz/dz
    if distance<0 then return nil end
    return ox+distance*dx,oy+distance*dy
end
local function action(name)
    if name=='add' then
        if game:Add(game.draft) then game.draft={}; selected=#game.collection end
    elseif name=='clear' then game.draft={}; game.message='BUILDER CLEARED'
    elseif name=='edit' then game:StartEdit(selected)
    elseif name=='remove' then game:Remove(selected)
    elseif name=='save' then game:SaveEdit()
    elseif name=='cancel' then game:CancelEdit()
    elseif name=='begin' then
        if game.editing then game.message='FINISH OR CANCEL EDIT' else game:Begin() end
        direction,repeatTime,repeating=0,0,false
    end
end
local function fitCamera()
    if not camera then return end
    local w,h=Aster.Input.GetViewportSize()
    if not w then return end
    local fov=math.min(3.0,2*math.atan(math.max(12,18.5*h/w)/36))
    local current,near,far=camera:GetCamera()
    if math.abs(fov-current)>0.0001 then camera:SetCamera(fov,near,far) end
end
return {
    OnCreate=function(self)
        controller=self
        for _,e in ipairs(Aster.GetEntities()) do if e:GetCamera() then camera=e; break end end
        local overrides,initial={},{}
        for _,e in ipairs(Aster.GetEntities()) do
            local name=e:GetName()
            if Config.Developer then
                local key,value=name:match('^BlockForge config (%w+)=(%S+)$')
                assert(not name:match('^BlockForge config ') or key, 'Malformed configuration tag')
                if key then
                    assert(overrides[key]==nil, 'Duplicate configuration: '..key)
                    if value=='true' then value=true elseif value=='false' then value=false else value=assert(tonumber(value),'Invalid config number') end
                    overrides[key]=value
                end
                local x,y=name:match('^BlockForge initial (%d+) (%d+)$')
                assert(not name:match('^BlockForge initial ') or x, 'Malformed initial cell tag')
                if x then initial[#initial+1]={tonumber(x),tonumber(y)} end
            end
        end
        game=Game.New(configuration(overrides),initial)
        view=View.New(); resetInput(); render()
    end,
    OnUpdate=function(self,dt)
        fitCamera()
        if not Aster.Input.IsFocused() then
            if mouseX then mouseX,mouseY=nil,nil; render() end
            return
        end
        if pressed('R') then game:Restart(); resetInput(); render(); return end
        if pressed('P') then game:Pause(); direction,repeatTime,repeating=0,0,false; render(); return end
        if game.phase=='paused' or game.phase=='over' then return end
        local right=down('Right') or down('D')
        local left=down('Left') or down('A')
        local nextDirection=right==left and 0 or right and 1 or -1
        local rp=pressed('Right') or pressed('D')
        local lp=pressed('Left') or pressed('A')
        local dx=rp==lp and 0 or rp and 1 or -1
        if dx~=0 or nextDirection~=direction then
            if dx==0 then dx=nextDirection end
            direction,repeatTime,repeating=nextDirection,0,false
        elseif direction~=0 then
            repeatTime=repeatTime+dt
            local interval=repeating and 0.075 or 0.2
            if repeatTime>=interval then dx=direction; repeatTime=repeatTime-interval; repeating=true end
        end
        local px,py=point()
        local changed=px~=mouseX or py~=mouseY
        if changed then keyboardMode=false end
        mouseX,mouseY=px,py
        if game.phase=='fabrication' then
            if dx~=0 or pressed('Up') or pressed('Down') or pressed('W') or pressed('S') or pressed('Space') then keyboardMode=true end
            cursorX=math.max(0,math.min(game.c.Grid-1,cursorX+dx))
            if pressed('Up') or pressed('W') then cursorY=math.min(game.c.Grid-1,cursorY+1); changed=true end
            if pressed('Down') or pressed('S') then cursorY=math.max(0,cursorY-1); changed=true end
            if pressed('Space') then
                local occupied=false
                for _,p in ipairs(game.draft) do if p[1]==cursorX and p[2]==cursorY then occupied=true end end
                game:Paint(cursorX,cursorY,not occupied); changed=true
            end
            if pressed('C') then action('clear'); changed=true end
            if pressed('Enter') then action(game.editing and 'save' or 'add'); changed=true end
            if pressed('E') then action('edit'); changed=true end
            if pressed('Q') then action('cancel'); changed=true end
            if pressed('Tab') and not game.editing then selected=selected%math.max(1,#game.collection)+1; changed=true end
            if pressed('Backspace') then action('remove'); changed=true end
            for i=1,10 do if pressed(tostring(i%10)) then game:SetColor(i); changed=true end end
            if pressed('F') then action('begin'); changed=true end
            local leftClick=Aster.Input.WasMousePressed('Left')
            local rightClick=Aster.Input.WasMousePressed('Right')
            if leftClick or rightClick then
                keyboardMode=false
                local cx,cy=point(leftClick and 'Left' or 'Right')
                local hit,value,cy=UI.Hit(game,selected,cx,cy)
                if hit=='grid' and leftClick~=rightClick then
                    game:Paint(value,cy,leftClick); game.message=select(2,game:CheckDraft(game.draft,game.editing))
                elseif hit=='color' and leftClick then game:SetColor(value)
                elseif hit=='piece' and leftClick then selected=value; game.message='SELECTED PIECE '..game.collection[value].id
                elseif hit=='button' and leftClick then
                    if value.enabled then action(value.id)
                    elseif value.id=='add' or value.id=='save' then game.message=select(2,game:CheckDraft(game.draft,game.editing))
                    elseif value.id=='begin' then game.message=game.editing and 'FINISH OR CANCEL EDIT' or 'MAKE MINIMUM BATCH FIRST'
                    else game.message='ACTION UNAVAILABLE' end
                end
                changed=true
            end
        else
            if dx~=0 then game:Move(dx,0) end
            if pressed('Up') or pressed('X') then game:Rotate(1); changed=true end
            if pressed('Z') then game:Rotate(-1); changed=true end
            if pressed('Space') then game:Drop(); changed=true
            else
                if pressed('Down') or pressed('S') then
                    if not game:Move(0,-1) then game:Lock() end
                    game.gravity=0; changed=true
                end
                changed=game:Tick(dt,down('Down') or down('S')) or changed
            end
        end
        if changed or dx~=0 then render() end
    end,
    OnDestroy=function(self) if view then view:Destroy() end end
}
