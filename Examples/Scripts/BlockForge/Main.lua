local game,view,controller,camera,cursorX,cursorY,selected,direction,repeatTime,repeating,mouseX,mouseY,keyboardMode,app,settings,initial
local function pressed(key) return Aster.Input.WasKeyPressed(key) end
local function down(key) return Aster.Input.IsKeyDown(key) end
local function render()
    if app.screen~='game' then
        view:RenderScreen(app,mouseX,mouseY)
        controller:SetName(string.format('BlockForge screen=%s credits=%d reserve=%d training=%d completed=%d failed=%d',
            app.screen,app.career.credits,app.career.reserve,app.career.training,app.career.completed,app.career.failed))
        return
    end
    selected=math.max(1,math.min(selected,#game.collection))
    view:Render(game,cursorX,cursorY,selected,not keyboardMode and mouseX or nil,not keyboardMode and mouseY or nil,app)
    local a=game.active
    local queue={}
    for _,p in ipairs(game.queue) do queue[#queue+1]=p.id end
    controller:SetName(string.format('BlockForge phase=%s material=%d batch=%d processed=%d lines=%d score=%d cycles=%d recovered=%d largest=%d x=%d y=%d rotation=%d queue=%s seed=%d selected=%d editing=%d color=%d draft=%d scrap=%d bonus=%d piece=%d serial=%d',
        game.phase,game.material,#game.collection,game.processed,game.lines,game.score,game.cycles,game.recovered,game.largest,
        a and a.x or 0,a and a.y or 0,a and a.rotation or 0,table.concat(queue,','),game.c.Seed,selected,game.editing or 0,game.draftColor,#game.draft,game.scrap,game.award.bonus,a and a.piece.id or 0,game.serial))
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
local function showGame(nextGame,mode,interrupted)
    game=nextGame; app.game=game; app.mode=mode; app.overlay=true; app.hint=false
    app.screen=mode=='career' and 'briefing' or 'game'
    app.fullBlueprint=false
    app.interrupted=interrupted==true
    resetInput()
end
local function ask(action,text)
    app.confirmAction=action; app.confirmText=text; app.confirmReturn=app.screen; app.screen='confirm'
end
local function showReport(report,target)
    app.report=report; app.afterReport=target; app.screen='report'; app.game=nil; game=nil; app.hint=false
end
local function persist()
    if app.transient then return end
    local ok=Aster.WriteSave('profile',Saves.Encode(app.profile))
    if not ok then
        app.saveReturn=app.screen
        app.screen='save-error'
    end
end
local function checkpoint()
    app.profile[app.slot]=Saves.EncodeCareer(app.career)
    persist()
end
local function appAction(name)
    if name=='puzzles' then
        if not app.puzzleConfigs then
            app.puzzleConfigs={}
            for i,order in ipairs(Puzzles.Orders) do
                app.puzzleConfigs[i]=Puzzles.Config(order,app.puzzleOverrides)
            end
        end
        game=nil; app.game=nil; app.hint=false; app.screen='puzzles'
    elseif name:match('^puzzle[1-5]$') then
        local index=tonumber(name:sub(-1))
        local order,c=Puzzles.Orders[index],app.puzzleConfigs[index]
        if Puzzles.Fits(order,c) then showGame(Game.New(c,order.Start,order),'puzzle') end
    elseif name=='puzzle-restart' then
        game:Restart(); showGame(game,'puzzle')
    elseif name=='career' then
        app.screen=app.profileError and 'profile-error' or 'slots'
    elseif name:match('^slot[123]$') then
        local slot=tonumber(name:sub(-1))
        local saved=app.profile[slot]
        app.slot=slot
        app.career=saved and Saves.DecodeCareer(saved,settings) or Career.New(settings)
        if app.career.active then showGame(app.career.active.Game,'career',true)
        elseif app.career.trainingComplete then app.screen='terminal'
        else assert(app.career:StartTraining()); showGame(app.career.active.Game,'career'); checkpoint() end
    elseif name:match('^delete[123]$') then
        app.deleteSlot=tonumber(name:sub(-1))
        if app.profile[app.deleteSlot] then ask('delete','DELETE CAREER SLOT '..app.deleteSlot) end
    elseif name=='save-retry' then
        app.screen=app.saveReturn
        persist()
    elseif name=='endless' then showGame(Game.New(settings,initial),'endless')
    elseif name=='play' then app.screen='game'; app.interrupted=false
    elseif name=='next' then app.career.offerPage=(app.career.offerPage+1)%3; checkpoint()
    elseif name:match('^select[123]$') then
        app.offer=tonumber(name:sub(-1))
    elseif name=='accept' then
        local order=app.career:Offers()[app.offer]
        if order and app.career:Start(order,false) then showGame(app.career.active.Game,'career'); checkpoint() end
    elseif name=='continue' then
        if app.afterReport=='menu' then app.screen='menu'
        elseif not app.career.trainingComplete then
            assert(app.career:StartTraining()); showGame(app.career.active.Game,'career'); checkpoint()
        else app.screen='terminal' end
    elseif name=='blueprint' then app.fullBlueprint=not app.fullBlueprint
    elseif name=='overlay' then app.overlay=not app.overlay
    elseif name=='hint' then app.hint=not app.hint
    elseif name=='reset' then app.deleteSlot=app.slot; ask('delete','DELETE CAREER SLOT '..app.slot)
    elseif name=='menu' then
        if app.mode=='puzzle' and game then appAction('puzzles')
        elseif game then ask('menu',app.mode=='career' and 'ABANDON THE ACTIVE ASSIGNMENT AND RETURN TO MAIN MENU' or 'END THIS ENDLESS RUN AND RETURN TO MAIN MENU') else app.screen='menu' end
    elseif name=='retry' then
        ask('retry',app.career.active and app.career.active.Training and 'RETRY TRAINING FROM ITS ORIGINAL SNAPSHOT' or 'ABANDON THIS JOB  LOSSES WILL BE SETTLED  RETURN TO TERMINAL')
    elseif name=='no' then app.screen=app.confirmReturn
    elseif name=='yes' then
        local pending=app.confirmAction
        if pending=='delete' then app.profile[app.deleteSlot]=false; app.screen='slots'; persist()
        elseif pending=='retry' and app.career.active and app.career.active.Training then
            assert(app.career:RetryTraining()); showGame(app.career.active.Game,'career'); checkpoint()
        elseif app.career.active then showReport(assert(app.career:Settle(true)),pending=='menu' and 'menu' or 'terminal'); checkpoint()
        else game=nil; app.game=nil; app.screen='menu' end
    end
end
local function settleIfNeeded()
    if not game or (game.phase~='complete' and game.phase~='failed') then return end
    if app.mode=='puzzle' then app.screen='puzzle-result'
    elseif app.mode=='career' then
        showReport(assert(app.career:Settle()),'terminal'); checkpoint()
    end
end
return {
    OnCreate=function(self)
        controller=self
        for _,e in ipairs(Aster.GetEntities()) do if e:GetCamera() then camera=e; break end end
        local overrides={}
        initial={}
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
        settings=configuration(overrides)
        Game.ValidateInitial(settings,initial)
        app={screen='menu',offer=1,career=Career.New(settings),overlay=true,hint=false,puzzleOverrides=overrides}
        local data,reason=Aster.ReadSave('profile')
        app.profile={}
        app.transient=reason=='disabled'
        if data then
            local profile=Saves.Decode(data,settings)
            if profile then app.profile=profile else app.profileError=true end
        elseif reason~='missing' and reason~='disabled' then app.profileError=true end
        view=View.New(); resetInput()
        if settings.StartInEndless then appAction('endless') end
        render()
    end,
    OnUpdate=function(self,dt)
        fitCamera()
        if not Aster.Input.IsFocused() then
            if mouseX then mouseX,mouseY=nil,nil; render() end
            return
        end
        if app.screen~='game' then
            local selectedAction
            if app.screen=='menu' then
                if pressed('1') then selectedAction='career' elseif pressed('2') then selectedAction='endless'
                elseif Config.Developer and pressed('3') then selectedAction='puzzles' end
            elseif app.screen=='puzzles' then
                if pressed('M') then selectedAction='menu' end
                for i=1,5 do if pressed(tostring(i)) then selectedAction='puzzle'..i end end
            elseif app.screen=='puzzle-result' then
                if pressed('M') then selectedAction='puzzles' elseif pressed('R') then selectedAction='puzzle-restart' end
            elseif app.screen=='slots' then
                for i=1,3 do if pressed(tostring(i)) then selectedAction='slot'..i end end
                if pressed('M') then selectedAction='menu' end
            elseif app.screen=='save-error' then
                if pressed('Enter') then selectedAction='save-retry' end
            elseif app.screen=='profile-error' then
                if pressed('M') then selectedAction='menu' end
            elseif app.screen=='briefing' then
                if pressed('Enter') then selectedAction='play' elseif pressed('M') then selectedAction='menu' end
            elseif app.screen=='confirm' then
                if pressed('Enter') then selectedAction='yes' elseif pressed('Q') then selectedAction='no' end
            elseif app.screen=='report' then if pressed('Enter') then selectedAction='continue' end
            elseif app.screen=='terminal' then
                if pressed('M') then selectedAction='menu' elseif pressed('N') then selectedAction='next' elseif pressed('R') then selectedAction='reset' end
                if pressed('Enter') then selectedAction='accept'
                elseif pressed('Up') then selectedAction='select'..((app.offer+1)%3+1)
                elseif pressed('Down') then selectedAction='select'..(app.offer%3+1) end
                for i=1,3 do if pressed(tostring(i)) then selectedAction='select'..i end end
            end
            if Aster.Input.WasMousePressed('Left') then
                local x,y=point('Left'); local b=UI.HitApp(app,x,y)
                if b and b.enabled then selectedAction=b.id end
            end
            local px,py=point()
            local hovered=UI.HitApp(app,px,py)
            local hoverId=hovered and hovered.id
            local mouseDown=Aster.Input.IsMouseDown('Left')
            local hoverChanged=app.hover~=hoverId or app.mouseDown~=mouseDown
            app.mouseDown=mouseDown
            app.hover=hoverId
            mouseX,mouseY=px,py
            if selectedAction then appAction(selectedAction); render()
            elseif hoverChanged then render() end
            return
        end
        if pressed('M') then appAction('menu'); render(); return end
        if game.order and pressed('V') then appAction('blueprint'); render(); return end
        if game.order and pressed('B') then appAction('overlay'); render(); return end
        if game.order and pressed('H') then appAction('hint'); render(); return end
        if Aster.Input.WasMousePressed('Left') then
            local x,y=point('Left'); local b=UI.HitApp(app,x,y)
            if b and b.enabled then appAction(b.id); render(); return end
        end
        if pressed('R') then
            if app.mode=='career' then appAction('retry')
            elseif app.mode=='puzzle' then appAction('puzzle-restart')
            else game:Restart(); resetInput() end
            render(); return
        end
        if pressed('P') then game:Pause(); direction,repeatTime,repeating=0,0,false; render(); return end
        if app.hint or game.phase=='paused' or game.phase=='over' then return end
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
        local mouseDown=Aster.Input.IsMouseDown('Left')
        local changed=px~=mouseX or py~=mouseY or app.mouseDown~=mouseDown
        app.mouseDown=mouseDown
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
        settleIfNeeded()
        if changed or dx~=0 or app.screen~='game' then render() end
    end,
    OnDestroy=function(self) if view then view:Destroy() end end
}
