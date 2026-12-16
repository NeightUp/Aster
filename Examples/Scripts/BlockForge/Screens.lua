-- Screen presentation and small shared display helpers; no economic or simulation mutations.
function View:Finish()
    for i=self.used+1,#self.pool do
        local item=self.pool[i]
        if item.mesh then item.entity:RemoveMeshRenderer(); item.mesh=nil end
    end
end
function View:Buttons(buttons)
    for _,b in ipairs(buttons) do
        self:Rect('BlockForge app button '..b.id,b.enabled and UI.Button or UI.Disabled,b,0.05)
        self:Text(b.label,b.x+0.3,b.y+0.35,math.min(0.85,(b.w-0.6)/(#b.label*0.48)))
    end
end
function View:Wrapped(text,x,y,width,scale,z)
    local line=''
    for word in string.upper(text):gmatch('%S+') do
        if #line+#word+1>width and #line>0 then self:Text(line,x,y,scale,z); y=y-0.85; line='' end
        line=line=='' and word or line..' '..word
    end
    if #line>0 then self:Text(line,x,y,scale,z) end
    return y-0.85
end
function View:BoardPreview(cells,width,height,x,y,size,name)
    local scale=size/math.max(width,height)
    self:Rect(name..' background',UI.Panel,{x=x,y=y,w=width*scale,h=height*scale},-0.2)
    self:Rect(name..' border',UI.Ghost,{x=x,y=y,w=width*scale,h=height*scale},0)
    for _,p in ipairs(cells) do self:Item(name,0,x+(p[1]+0.5)*scale,y+(p[2]+0.5)*scale,scale*0.9,scale*0.9,0.05) end
    if #cells==0 then self:Text('EMPTY',x+0.1,y+size*0.5,0.6) end
end
function View:Blueprint(g,app)
    local order=g.order
    local progress=Objectives.Inspect(g.board,order)
    self:Rect('BlockForge blueprint panel',UI.Panel,{x=2.6,y=4,w=14.8,h=6.3},0.01)
    self:Text('TARGET',3,9.4,0.8)
    self:BoardPreview(order.Target,order.Width,order.Height,3,4.3,4.8,'BlockForge target preview')
    self:Text('CORRECT '..progress.correct,6.6,9.1,0.8)
    self:Text('MISSING '..progress.missing,6.6,8.1,0.8)
    self:Text('UNWANTED '..progress.unwanted,6.6,7.1,0.8)
    self:Text('WASTE LEFT '..progress.waste,6.6,6.1,0.8)
    self:Text(g.phase=='processing' and 'BATCH IN PROGRESS' or 'EXACT MATCH REQUIRED',6.6,5.2,0.72)
    if app then
        self:Text('CREDITS '..app.career.credits,3,10.7,0.8)
        if app.hint then
            self:Rect('BlockForge hint panel',UI.Panel,{x=-17,y=-5,w=34,h=8},0.6)
            self:Text(order.Name,-16,1.8,0.95,0.8)
            self:Wrapped(order.Hint,-16,0.3,52,0.9,0.8)
            self:Text('H TO CLOSE HINT',-16,-3.4,0.8,0.8)
        end
    end
end
function View:RenderScreen(app)
    self.used=0
    self:Rect('BlockForge terminal background',UI.Panel,{x=-18,y=-11.5,w=36,h=23},-0.5)
    self:Text('BLOCKFORGE',-17,10.5,1.3)
    if app.screen=='menu' then
        self:Text('WORK ORDER FOUNDATIONS',-9,7.5,1.05)
        self:Wrapped('AN INDUSTRIAL FABRICATION AND ENGINEERING WORKSTATION',-12,5.8,45,0.9)
        self:Text('CAREER IS THE PRIMARY MODE',-8,-3,0.8)
        if app.transient then self:Text('TEMPORARY PLAY SESSION',-12,-5,0.8) end
        self:Text('EXIT WITH THE WINDOW CLOSE BUTTON',-10,-6.5,0.8)
    elseif app.screen=='slots' then
        self:Text('CAREER SLOTS',-7,10.5,1.05)
        for i=1,3 do
            local y=3-(i-1)*5
            local saved=app.profile[i]
            self:Text('CAREER '..i,-16,y+3,1)
            if saved then
                local c=Saves.DecodeCareer(saved,app.career.options)
                self:Text((c.trainingComplete and 'TRAINED' or 'TRAINING '..c.training)..'  CREDITS '..c.credits..
                    '  RESERVE '..c.reserve..'  PASSED '..c.completed,-16,y+1.8,0.77)
            else self:Text('EMPTY SLOT',-16,y+1.8,0.77) end
        end
    elseif app.screen=='save-error' then
        self:Text('CAREER SAVE FAILED',-12,6,1.1)
        self:Wrapped('PREVIOUS CHECKPOINT RETAINED  RETRY TO CONTINUE',-12,3.5,45,0.9)
    elseif app.screen=='profile-error' then
        self:Text('CAREER DATA UNAVAILABLE',-12,6,1.1)
        self:Wrapped('CHECK STORAGE ACCESS OR RESTORE A BACKUP  EXISTING DATA WILL BE KEPT',-12,3.5,45,0.9)
    elseif app.screen=='briefing' then
        local order=app.game.order
        self:Text(order.Name,-15,8.5,1.1)
        self:Wrapped(order.Description,-15,6.9,55,0.9)
        self:Text('STARTING CHAMBER',-14,4.5,0.85); self:Text('REQUIRED BLUEPRINT',3,4.5,0.85)
        self:BoardPreview(order.Start,order.Width,order.Height,-14,-5,8.5,'BlockForge briefing start')
        self:BoardPreview(order.Target,order.Width,order.Height,3,-5,8.5,'BlockForge briefing target')
        self:Text('ISSUED '..order.Allocation..'  MINIMUM BATCH '..order.Constraints.MinBatch,-15,-6.7,0.9)
        self:Text(app.interrupted and 'INTERRUPTED ASSIGNMENT RESTARTED AT ACCEPTANCE' or 'H SHOWS AN OPTIONAL SOLUTION HINT DURING PLAY',-15,-8,0.8)
    elseif app.screen=='confirm' then
        self:Text('CONFIRM ACTION',-9,6,1.2)
        self:Wrapped(app.confirmText,-12,3.8,45,0.95)
        self:Text('NO CHANGES UNTIL CONFIRMED',-10,0.5,0.85)
    elseif app.screen=='terminal' then
        local c=app.career
        self:Text('CAREER TERMINAL',-7,10.5,1.1)
        self:Text('CREDITS '..c.credits..'  RESERVE '..c.reserve,-17,9.1,0.95)
        self:Text('PASSED '..c.completed..'  FAILED '..c.failed,3,9.1,0.85)
        for i,order in ipairs(c:Offers()) do
            local x=-17+(i-1)*11.5
            self:Rect('BlockForge order card '..i,UI.Button,{x=x,y=-8.3,w=10.8,h=16.7},-0.3)
            self:Text(i..' '..order.Name,x+0.35,7.3,math.min(0.85,10/(#order.Name+2)/0.48))
            self:Text(order.Category,x+0.35,6.3,0.7)
            self:Text(order.Difficulty,x+0.35,5.4,0.75)
            self:Text('START',x+0.5,4.2,0.8); self:Text('TARGET',x+5.5,4.2,0.8)
            self:BoardPreview(order.Start,order.Width,order.Height,x+0.6,-2,5.7,'BlockForge order start')
            self:BoardPreview(order.Target,order.Width,order.Height,x+5.6,-2,5.7,'BlockForge order target')
            self:Wrapped(order.Description,x+0.35,-3,28,0.65)
            self:Text('ISSUED '..order.Allocation..'  PAY '..order.Pay,x+0.35,-5.5,0.75)
            self:Text('RESERVE NEEDED '..order.RequiredReserve,x+0.35,-6.4,0.7)
        end
    elseif app.screen=='report' then
        local r=app.report
        self:Text(r.Success and 'WORK ORDER COMPLETE' or 'WORK ORDER FAILED',-11,8.6,1.15)
        self:Text(r.Order.Name,-15,7.2,1)
        self:Text('CORRECT '..r.Inspection.correct..'  MISSING '..r.Inspection.missing..'  UNWANTED '..r.Inspection.unwanted..'  WASTE '..r.Inspection.waste,-15,5.8,0.8)
        self:Text('MATERIAL ISSUED '..r.Issued,-15,4.3,0.95)
        self:Text('CONSUMED '..r.Consumed..'  REFERENCE '..r.Reference,-15,3,0.95)
        local efficiency=r.Success and r.Consumed>0 and (math.floor(r.Reference/r.Consumed*100)..' PCT') or 'NOT RATED'
        self:Text('RECOVERED '..r.Recovered..'  EFFICIENCY '..efficiency,-15,1.7,0.85)
        self:Text('RESERVE '..r.StartingReserve..' TO '..r.EndingReserve..(r.ReserveDelta>=0 and '  GAIN ' or '  LOSS ')..math.abs(r.ReserveDelta),-15,0.4,0.9)
        self:Text('CYCLES '..r.Cycles..'  PIECES '..r.Pieces..'  LINES '..r.Lines..'  BEST '..r.Largest,-15,-0.9,0.85)
        self:Text('BASE PAY '..r.Base..'  EFFICIENCY BONUS '..r.Bonus,-15,-2.2,0.95)
        self:Text('COMPENSATION '..r.Total..'  CREDITS '..r.Credits,-15,-3.5,0.95)
        self:Wrapped(r.StarterMaterial and ('TRAINING COMPLETE  STARTER MATERIAL '..r.StarterMaterial..' AND CREDITS '..r.StarterCredits) or r.Feedback,-15,-5,49,0.85)
        if not r.Success then self:Wrapped(r.Reason,-15,-7,49,0.75)
        elseif r.Training then self:Text('TRAINING STOCK IS SEPARATE FROM CAREER RESERVES',-15,-7.2,0.75) end
    end
    self:Buttons(UI.AppButtons(app)); self:Finish()
end
