local game,view,controller,cursorX,cursorY,selected,direction,repeatTime,repeating
local function pressed(key) return Aster.Input.WasKeyPressed(key) end
local function down(key) return Aster.Input.IsKeyDown(key) end
local function render()
    selected=math.max(1,math.min(selected,#game.collection))
    view:Render(game,cursorX,cursorY,selected)
    local a=game.active
    local queue={}
    for _,p in ipairs(game.queue) do queue[#queue+1]=p.id end
    controller:SetName(string.format('BlockForge phase=%s material=%d batch=%d processed=%d lines=%d score=%d cycles=%d recovered=%d largest=%d x=%d y=%d rotation=%d queue=%s seed=%d',
        game.phase,game.material,#game.collection,game.processed,game.lines,game.score,game.cycles,game.recovered,game.largest,
        a and a.x or 0,a and a.y or 0,a and a.rotation or 0,table.concat(queue,','),game.c.Seed))
end
local function resetInput()
    cursorX,cursorY,selected,direction,repeatTime,repeating=0,0,1,0,0,false
end
return {
    OnCreate=function(self)
        controller=self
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
        if not Aster.Input.IsFocused() then return end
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
        local changed=false
        if game.phase=='fabrication' then
            cursorX=math.max(0,math.min(game.c.Grid-1,cursorX+dx))
            if pressed('Up') or pressed('W') then cursorY=math.min(game.c.Grid-1,cursorY+1); changed=true end
            if pressed('Down') or pressed('S') then cursorY=math.max(0,cursorY-1); changed=true end
            if pressed('Space') then
                local removed=false
                for i,p in ipairs(game.draft) do
                    if p[1]==cursorX and p[2]==cursorY then table.remove(game.draft,i); removed=true; break end
                end
                if not removed then game.draft[#game.draft+1]={cursorX,cursorY} end
                changed=true
            end
            if pressed('C') then game.draft={}; changed=true end
            if pressed('Enter') then if game:Add(game.draft) then game.draft={} end; changed=true end
            if pressed('Tab') then selected=selected%math.max(1,#game.collection)+1; changed=true end
            if pressed('Backspace') then game:Remove(selected); selected=math.min(selected,math.max(1,#game.collection)); changed=true end
            if pressed('F') then game:Begin(); direction,repeatTime,repeating=0,0,false; changed=true end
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
