-- Shared world-space UI geometry, used by both drawing and hit testing.
local UI={Primary={career=true,play=true,accept=true,begin=true,continue=true,['save-retry']=true},Ghost=10,Empty=11,Panel=12,Button=13,Disabled=14,Hover=15,Danger=16,Frame=17,Highlight=18,Missing=19,Correct=20,Unwanted=21}
function UI.IsFabrication(g)
    return g.phase=='fabrication' or (g.phase=='paused' and g.previous=='fabrication')
end
function UI.Zones()
    return {
        board={x=-17.3,y=-10.25,w=10.6,h=20.5},
        workstation={x=-6,y=-8.6,w=8,h=18.9},
        inventory={x=2.6,y=-8.6,w=14.8,h=18.9},
        footer={x=-6,y=-11.3,w=23.4,h=2.05},
        current={x=-6,y=-7.8,w=10.8,h=18.1},
        next={x=5.4,y=-7.8,w=12,h=18.1}
    }
end
function UI.Economy(g)
    if g.cycles==0 then return 'STARTING SUPPLY '..g.c.StartingMaterial end
    return 'CYCLE '..g.cycles..(g.order and '  RECOVER ' or ('  REFILL '..g.award.base..'  RECOVER '))..g.award.recovered..'  UNSPENT '..g.award.carry
end
function UI.ScrapLabel(g)
    if g.award.bonus>0 then return 'SCRAP BONUS '..g.award.bonus end
    return g.scrap>0 and 'SCRAP SAVED' or ''
end
function UI.Controls(g)
    if g.order and g.phase=='paused' then return 'P RESUME  R RETRY  M MENU' end
    if g.order then return g.phase=='processing' and 'AD MOVE  DOWN SOFT DROP  XZ ROTATE  SPACE DROP  B OVERLAY  M MENU' or 'LEFT PLACE  RIGHT REMOVE  ENTER ADD SAVE  B OVERLAY  H HINT  M MENU' end
    if g.phase=='paused' then return 'P RESUME  R RESTART' end
    if g.phase=='over' then return 'R RESTART THE SAME SEED' end
    if g.phase=='processing' then return 'AD MOVE  DOWN SOFT DROP  XZ ROTATE  SPACE DROP  P PAUSE  R RESTART' end
    return g.editing and 'LEFT PLACE  RIGHT REMOVE  ENTER SAVE  Q CANCEL  P PAUSE' or
        'LEFT PLACE  RIGHT REMOVE  ENTER ADD  F PROCESS  P PAUSE  R RESTART'
end
function UI.Grid(c)
    return -5.5,1.0,7/c.Grid
end
function UI.Tile(index,g)
    if g and g.order then return {x=3+((index-1)%4)*3.5,y=0.5-math.floor((index-1)/4)*2.8,w=3.2,h=2.6} end
    return {x=3+((index-1)%4)*3.5,y=1.5-math.floor((index-1)/4)*3.6,w=3.2,h=3.3}
end
function UI.Contains(r,x,y)
    return x and x>=r.x and y>=r.y and x<r.x+r.w and y<r.y+r.h
end
function UI.Buttons(g,selected)
    local fabrication=g.phase=='fabrication'
    local valid=g:CheckDraft(g.draft,g.editing)
    local piece=g.collection[selected]~=nil
    local buttons={
        {id=g.editing and 'save' or 'add',label=g.editing and 'SAVE CHANGES' or 'ADD PIECE',x=-5.5,y=-3.3,w=7,h=1.3,enabled=fabrication and valid},
        {id='clear',label='CLEAR BUILDER',x=-5.5,y=-4.9,w=7,h=1.3,enabled=fabrication and #g.draft>0},
        {id='cancel',label='CANCEL EDIT',x=-5.5,y=-6.5,w=7,h=1.3,enabled=fabrication and g.editing~=nil},
        {id='begin',label='BEGIN PROCESSING',x=-5.5,y=-8.3,w=7,h=1.5,enabled=fabrication and not g.editing and #g.collection>=g.c.MinBatch},
        {id='edit',label='EDIT SELECTED',x=3,y=7,w=6.7,h=1.3,enabled=fabrication and not g.editing and piece},
        {id='remove',label='REMOVE SELECTED',x=10,y=7,w=6.7,h=1.3,enabled=fabrication and not g.editing and piece}
    }
    if g.order then buttons[5].y=-7.2; buttons[6].y=-7.2; buttons[5].h=1.1; buttons[6].h=1.1 end
    return buttons
end
function UI.Hit(g,selected,x,y)
    if g.phase~='fabrication' or not x then return nil end
    for _,b in ipairs(UI.Buttons(g,selected)) do if UI.Contains(b,x,y) then return 'button',b end end
    local gx,gy,step=UI.Grid(g.c)
    if UI.Contains({x=gx,y=gy,w=7,h=7},x,y) then return 'grid',math.floor((x-gx)/step),math.floor((y-gy)/step) end
    for i=1,10 do
        if UI.Contains({x=-5.5+(i-1)*0.7,y=-1.4,w=0.64,h=0.65},x,y) then return 'color',i end
    end
    if not g.editing then
        for i=1,#g.collection do if UI.Contains(UI.Tile(i,g),x,y) then return 'piece',i end end
    end
end

function UI.AppButtons(app)
    local function button(id,label,x,y,w,h,enabled)
        return {id=id,label=label,x=x,y=y,w=w,h=h,enabled=enabled~=false}
    end
    if app.screen=='menu' then
        local buttons={button('career','Career mode / 1',-8,2,16,2),
            button('endless','Endless mode / 2',-8,-1,16,2)}
        if Config.Developer then buttons[#buttons+1]=button('puzzles','Puzzle experiments / 3',-8,-4,16,2) end
        return buttons
    end
    if app.screen=='puzzles' then
        local buttons={button('menu','Main menu / M',-17,-10.5,8,1.2)}
        for i,order in ipairs(Puzzles.Orders) do
            local enabled=Puzzles.Fits(order,app.puzzleConfigs[i])
            buttons[#buttons+1]=button('puzzle'..i,i..'. '..order.Name..(enabled and '' or ' / Invalid setup'),
                -15,4.8-(i-1)*2.5,19,1.65,enabled)
        end
        return buttons
    end
    if app.screen=='puzzle-result' then
        return {button('puzzle-restart','Restart / R',-15,-5,12,1.5),button('puzzles','Puzzle selection / M',0,-5,15,1.5)}
    end
    if app.screen=='slots' then
        local buttons={button('menu','Main menu / M',-17,-10.5,8,1.2)}
        for i=1,3 do
            local y=3-(i-1)*5
            buttons[#buttons+1]=button('slot'..i,app.profile[i] and 'CONTINUE  '..i or 'NEW CAREER  '..i,-16,y,11,1.2)
            if app.profile[i] then buttons[#buttons+1]=button('delete'..i,'DELETE',9,y,6,1.2) end
        end
        return buttons
    end
    if app.screen=='save-error' then return {button('save-retry','Retry save / Enter',-8,-3,16,1.5)} end
    if app.screen=='profile-error' then return {button('menu','Main menu / M',-8,-3,16,1.5)} end
    if app.screen=='briefing' then return {button('play','Start assignment / Enter',-8,-10,16,1.5),button('menu','Menu / M',10,-10,7,1.5)} end
    if app.screen=='confirm' then return {
        button('yes','Confirm / Enter',-10,-2,9,1.6),button('no','Cancel / Q',1,-2,9,1.6)} end
    if app.screen=='report' then return {button('continue','Continue / Enter',-6,-9.5,12,1.5)} end
    if app.screen=='terminal' then
        local result={button('menu','Main menu / M',-17,-10.5,7,1.2),button('next','More jobs / N',-9,-10.5,8,1.2),button('reset','DELETE CAREER',9,-10.5,8,1.2)}
        local offers=app.career:Offers()
        for i,order in ipairs(offers) do
            local row=button('select'..i,i..'. '..order.Name,-17,5-(i-1)*2.3,12,1.65)
            row.selected=i==app.offer
            result[#result+1]=row
        end
        local affordable=app.career:CanAccept(offers[app.offer])
        result[#result+1]=button('accept',affordable and 'Accept work order / Enter' or 'Insufficient reserve',
            -2,-8.8,19,1.45,affordable)
        return result
    end
    local result={button('menu',app.mode=='puzzle' and 'Puzzles / M' or 'Menu / M',11.8,10.5,5.6,1)}
    if app.game and app.game.order then
        result[#result+1]=button('blueprint',app.fullBlueprint and 'Zoom / V' or 'Full / V',3,4.2,3.3,0.9)
        result[#result+1]=button('overlay',app.overlay and 'Overlay on / B' or 'Overlay off / B',6.6,4.2,10.2,0.9)
        result[#result+1]=button('hint',app.hint and 'Hide hint / H' or 'Show hint / H',-17,-10.9,10,0.8)
    end
    return result
end
function UI.Preview(width,height,x,y,size,maxWidth)
    local step=math.min(size/math.max(width,height),(maxWidth or size)/width)
    local w,h=width*step,height*step
    local t=0.11
    return step,UI.FrameRects(x,y,w,h,t)
end
function UI.FrameRects(x,y,w,h,t)
    return {
        {x=x-t,y=y-t,w=w+2*t,h=t}, {x=x-t,y=y+h,w=w+2*t,h=t},
        {x=x-t,y=y,w=t,h=h}, {x=x+w,y=y,w=t,h=h}
    }
end
function UI.HitApp(app,x,y)
    for _,b in ipairs(UI.AppButtons(app)) do if UI.Contains(b,x,y) then return b end end
end
