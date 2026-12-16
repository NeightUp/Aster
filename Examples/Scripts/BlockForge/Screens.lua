-- Screen presentation and small shared display helpers; no economic or simulation mutations.
function View:Finish()
    for i=self.used+1,#self.pool do
        local item=self.pool[i]
        if item.mesh then item.entity:RemoveMeshRenderer(); item.mesh=nil end
    end
end
function View:Buttons(buttons,mx,my)
    for _,b in ipairs(buttons) do
        local hovered=UI.Contains(b,mx,my)
        local destructive=b.id=='yes' or b.id=='reset' or b.id:match('^delete')
        local mesh=UI.Button
        if not b.enabled then mesh=UI.Disabled
        elseif hovered and Aster.Input.IsMouseDown('Left') then mesh=UI.Frame
        elseif hovered and UI.Primary[b.id] then mesh=UI.Frame
        elseif hovered or b.selected or UI.Primary[b.id] then mesh=UI.Hover
        elseif destructive then mesh=UI.Danger end
        self:Rect('BlockForge app button '..b.id,mesh,b,0.05)
        if b.selected then
            self:Rect('BlockForge selected control',3,{x=b.x,y=b.y,w=0.25,h=b.h},0.08)
        end
        self:Fit(b.label,b.x+0.32,b.y+b.h/2-0.25,b.w-0.64,0.88)
    end
end
function View:Wrapped(text,x,y,width,scale,z)
    for _,line in ipairs(Font.Wrap(DisplayText(text),width,scale)) do
        self:Fit(line,x,y,width,scale,z)
        y=y-scale*1.19
    end
    return y
end
function View:BoardPreview(cells,width,height,x,y,size,name,target,maxWidth,hideEmpty)
    local scale,frame=UI.Preview(width,height,x,y,size,maxWidth)
    local occupied={}
    for _,p in ipairs(cells) do occupied[p[2]*width+p[1]]=p end
    for _,border in ipairs(frame) do self:Rect(name..' frame',UI.Frame,border,0.06) end
    for row=0,height-1 do
        for column=0,width-1 do
            local p=occupied[row*width+column]
            local mesh=UI.Empty
            if p then mesh=target and 7 or p.waste and 3 or 0 end
            self:Item(name..' cell',mesh,x+(column+0.5)*scale,y+(row+0.5)*scale,scale,scale,0.08)
        end
    end
    if #cells==0 and not hideEmpty then self:Text('Empty',x,y-0.61,0.61) end
end
function View:Blueprint(g,app)
    local order=g.order
    local progress=Objectives.Inspect(g.board,order)
    self:Rect('BlockForge blueprint panel',UI.Panel,{x=2.6,y=4,w=14.8,h=6.3},0.01)
    self:Fit(order.Name,3,9.53,13.8,0.92)
    local rows=order.Height
    if not app.fullBlueprint then
        rows=math.min(order.Height,6)
        for _,p in ipairs(order.Target) do rows=math.max(rows,p[2]+1) end
    end
    self:BoardPreview(order.Target,order.Width,rows,3,6.03,3.1,'BlockForge target preview',true,3.05,true)
    self:Fit((#order.Target==0 and 'Empty / ' or 'Rows ')..'1-'..rows,3,5.24,3.3,0.66)
    self:Text('CORRECT '..progress.correct,6.8,8.6,0.79)
    self:Text('MISSING '..progress.missing,6.8,7.75,0.79)
    self:Text('UNWANTED '..progress.unwanted,6.8,6.9,0.79)
    self:Text('WASTE LEFT '..progress.waste,6.8,6.05,0.79)
    self:Text(g.phase=='processing' and 'BATCH IN PROGRESS' or 'EXACT MATCH REQUIRED',6.8,5.23,0.71)
    if app then
        self:Fit(app.mode=='puzzle' and 'Experiment' or 'Credits '..app.career.credits,5.8,10.75,5.6,0.85)
        if app.hint then
            self:Rect('BlockForge hint panel',UI.Panel,{x=-17,y=-5,w=34,h=8},0.6)
            self:Text(order.Name,-16,1.8,0.95,0.8)
            self:Wrapped(order.Hint,-16,0.3,30,0.9,0.8)
            self:Text('H TO CLOSE HINT',-16,-3.4,0.8,0.8)
        end
    end
end
function View:RenderScreen(app,mx,my)
    self.used=0
    self:Rect('BlockForge terminal background',UI.Panel,{x=-18,y=-11.5,w=36,h=23},-0.5)
    self:Text('BlockForge',-17,10.5,1.3)
    if app.screen=='menu' then
        self:Text('Industrial Workstation',-12,7.4,1.85)
        self:Text('BlockForge Industries / Fabrication and Reclamation',-12,5.8,0.91)
        if app.transient then self:Text('TEMPORARY PLAY SESSION',-12,-5,0.8) end
        self:Text('EXIT WITH THE WINDOW CLOSE BUTTON',-10,-6.5,0.8)
    elseif app.screen=='puzzles' then
        self:Text('Experimental Puzzle Pack 01',-15,8.3,1.36)
        self:Text('Independent work orders. R restarts, M returns, H shows a hint.',-15,7.1,0.82)
        if next(app.puzzleOverrides) then self:Text('Scene overrides are experimental and unverified.',-15,-6.5,0.85) end
    elseif app.screen=='puzzle-result' then
        self:Text(app.game.phase=='complete' and 'Puzzle solved' or 'Puzzle ended',-15,8,1.4)
        self:Text(app.game.order.Name,-15,6.5,1)
        self:Text(app.game.message,-15,4.5,0.95)
        self:Text('Rows cleared '..app.game.lines..' / Material recovered '..app.game.recovered,-15,3,0.9)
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
        self:Wrapped('PREVIOUS CHECKPOINT RETAINED  RETRY TO CONTINUE',-12,3.5,27,0.9)
    elseif app.screen=='profile-error' then
        self:Text('CAREER DATA UNAVAILABLE',-12,6,1.1)
        self:Wrapped('CHECK STORAGE ACCESS OR RESTORE A BACKUP  EXISTING DATA WILL BE KEPT',-12,3.5,27,0.9)
    elseif app.screen=='briefing' then
        local order=app.game.order
        self:Text(order.Name,-15,8.5,1.1)
        self:Wrapped(order.Description,-15,6.9,30,0.9)
        self:Text('STARTING CHAMBER',-14,4.5,0.85); self:Text('REQUIRED BLUEPRINT',3,4.5,0.85)
        self:BoardPreview(order.Start,order.Width,order.Height,-14,-5,8.5,'BlockForge briefing start')
        self:BoardPreview(order.Target,order.Width,order.Height,3,-5,8.5,'BlockForge briefing target',true)
        self:Text('ISSUED '..order.Allocation..'  MINIMUM BATCH '..order.Constraints.MinBatch,-15,-6.7,0.9)
        self:Text(app.interrupted and 'INTERRUPTED ASSIGNMENT RESTARTED AT ACCEPTANCE' or 'H SHOWS AN OPTIONAL SOLUTION HINT DURING PLAY',-15,-8,0.8)
    elseif app.screen=='confirm' then
        self:Text('CONFIRM ACTION',-9,6,1.2)
        self:Wrapped(app.confirmText,-12,3.8,27,0.95)
        self:Text('NO CHANGES UNTIL CONFIRMED',-10,0.5,0.85)
    elseif app.screen=='terminal' then
        local c=app.career
        local order=c:Offers()[app.offer]
        self:Text('Work orders',-7,10.5,1.3)
        self:Fit('Credits '..c.credits..' / Reserve '..c.reserve,-17,8.75,12,0.89)
        self:Fit('Passed '..c.completed..' / Failed '..c.failed,-17,7.5,12,0.82)
        self:Rect('BlockForge inspection panel',UI.Disabled,{x=-2.7,y=-9.1,w=20,h=18.4},-0.2)
        self:Fit(order.Name,-2,7.9,18.6,1.25)
        self:Fit(DisplayText(order.Category)..' / '..DisplayText(order.Difficulty),-2,6.62,18.5,0.82)
        self:Wrapped(order.Description,-2,5.45,18.6,0.79)
        self:Fit('Starting chamber',-1.4,3.05,5.1,0.82)
        self:Fit('Target blueprint',4.25,3.05,4.75,0.82)
        self:BoardPreview(order.Start,order.Width,order.Height,-1.4,-5.2,7.7,'BlockForge order start')
        self:BoardPreview(order.Target,order.Width,order.Height,4.25,-5.2,7.7,'BlockForge order target',true)
        self:Text('Issued: '..order.Allocation,9.2,2.2,0.82)
        self:Text('Reserve needed: '..order.RequiredReserve,9.2,1.15,0.82)
        self:Text('Base pay: '..order.Pay,9.2,0.1,0.82)
        self:Text('Efficiency bonus: '..order.EfficiencyBonus,9.2,-0.95,0.82)
        self.referenceNet=self.referenceNet or {}
        if self.referenceNet[order.Id]==nil then
            self.referenceNet[order.Id]=Reference.Solve(order).material-order.RequiredReserve
        end
        self:Text(string.format('Reference net: %+d',self.referenceNet[order.Id]),9.2,-2,0.82)
        self:Text(c:CanAccept(order) and 'Ready to accept' or 'Reserve too low',9.2,-3.55,0.88)
        self:Text('1-3 or arrows to inspect',-17,-2.6,0.79)
    elseif app.screen=='report' then
        local r=app.report
        self:Rect('BlockForge inspection result',r.Success and UI.Hover or UI.Danger,{x=-15,y=8.1,w=30,h=1.7},0.02)
        self:Text(r.Success and 'Inspection passed' or 'Inspection failed',-14.4,8.68,1.15)
        self:Text(r.Order.Name,-15,7.2,1)
        self:Text('CORRECT '..r.Inspection.correct..'  MISSING '..r.Inspection.missing..'  UNWANTED '..r.Inspection.unwanted..'  WASTE '..r.Inspection.waste,-15,5.8,0.8)
        self:Text('MATERIAL ISSUED '..r.Issued,-15,4.3,0.95)
        self:Text('CONSUMED '..r.Consumed..'  REFERENCE '..r.Reference,-15,3,0.95)
        local efficiency=r.Success and r.Consumed>0 and (math.floor(r.Reference/r.Consumed*100)..' PCT') or 'NOT RATED'
        self:Text('RECOVERED '..r.Recovered..'  EFFICIENCY '..efficiency,-15,1.7,0.85)
        self:Text('RESERVE '..r.StartingReserve..' TO '..r.EndingReserve..(r.ReserveDelta>=0 and '  GAIN ' or '  LOSS ')..math.abs(r.ReserveDelta),-15,0.4,0.9)
        self:Text('CYCLES '..r.Cycles..'  PIECES '..r.Pieces..'  LINES '..r.Lines..'  BEST '..r.Largest,-15,-0.9,0.85)
        if r.Training then
            self:Text(r.Success and ('Training progress: '..math.min(3,app.career.training-1)..' of 3') or 'Retry this training assignment',
                -15,-2.2,0.95)
        else
            self:Text('Base pay '..r.Base..' / Efficiency bonus '..r.Bonus,-15,-2.2,0.95)
            self:Text('Compensation '..r.Total..' / Account balance '..r.Credits,-15,-3.5,0.95)
        end
        self:Wrapped(r.StarterMaterial and ('TRAINING COMPLETE  STARTER MATERIAL '..r.StarterMaterial..' AND CREDITS '..r.StarterCredits) or r.Feedback,-15,-5,30,0.85)
        if not r.Success then self:Wrapped(r.Reason,-15,-7,30,0.75)
        elseif r.Training then self:Text('TRAINING STOCK IS SEPARATE FROM CAREER RESERVES',-15,-7.2,0.75) end
    end
    self:Buttons(UI.AppButtons(app),mx,my); self:Finish()
end
