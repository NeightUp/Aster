-- Session-only plain data, with no scene handles or filesystem access.
local Career={}
Career.__index=Career
function Career.New(options)
    return setmetatable({options=options,credits=0,reserve=0,scrap=0,training=1,trainingComplete=false,
        starterGranted=false,completed=0,failed=0,serial=0,offerPage=0},Career)
end
function Career:Offers()
    local library=WorkOrders.Jobs
    return {library[1],library[2+self.offerPage%3],library[2+(self.offerPage+1)%3]}
end
function Career:CanAccept(order)
    return order.Category~='TRAINING' and self.trainingComplete and not self.active and self.reserve>=order.RequiredReserve and
        self.reserve+order.Allocation>=WorkOrders.Config(order,0).MinBatch*WorkOrders.Config(order,0).MinSize*WorkOrders.Config(order,0).CellCost
end
function Career:StartTraining()
    if self.active or self.trainingComplete then return false end
    return self:Start(WorkOrders.Training[self.training],true)
end
function Career:Start(order,training)
    if self.active then return false end
    WorkOrders.Validate(order)
    if training then
        if self.trainingComplete or order~=WorkOrders.Training[self.training] then return false end
    elseif not self:CanAccept(order) then return false end
    self.serial=self.serial+1
    local reserve=training and 0 or self.reserve
    local scrap=training and 0 or self.scrap
    self.active={Id=self.serial,Order=order,Training=training,PreReserve=self.reserve,PreScrap=self.scrap,Settled=false,
        Game=Game.New(WorkOrders.Config(order,reserve),order.Start,order,scrap)}
    return true
end
function Career:RetryTraining()
    if not self.active or not self.active.Training then return false end
    local order=self.active.Order
    self.active=nil
    return self:Start(order,true)
end
function Career:Settle(abandon)
    local active=self.active
    if not active or active.Settled then return false end
    local game,order=active.Game,active.Order
    if not abandon and game.phase~='complete' and game.phase~='failed' then return false end
    local success=not abandon and game.phase=='complete'
    active.Settled=true
    local report={Order=order,Success=success,Training=active.Training,Inspection=Objectives.Inspect(game.board,order),
        Issued=order.Allocation,Consumed=game.manufactured,Recovered=game.recovered,Cycles=game.cycles,
        Pieces=game.processed,Lines=game.lines,Largest=game.largest,StartingReserve=active.PreReserve,
        Reason=abandon and 'ASSIGNMENT ABANDONED' or game.message,Reference=order.Reference.Expenditure}
    if active.Training then
        if success then self.training=self.training+1 end
        if self.training>#WorkOrders.Training and not self.starterGranted then
            self.trainingComplete=true; self.starterGranted=true
            self.reserve=self.reserve+self.options.CareerStarterMaterial
            self.credits=self.credits+self.options.CareerStarterCredits
            report.StarterMaterial=self.options.CareerStarterMaterial
            report.StarterCredits=self.options.CareerStarterCredits
        end
    else
        self.reserve,self.scrap=Economy.Settle(active.PreReserve,active.PreScrap,game.material,game.scrap,success)
        if success then self.completed=self.completed+1 else self.failed=self.failed+1 end
        self.offerPage=(self.offerPage+1)%3
    end
    report.Base,report.Bonus=Economy.Compensation(order,game.manufactured,success)
    report.Total=report.Base+report.Bonus
    self.credits=self.credits+report.Total
    report.EndingReserve=self.reserve; report.ReserveDelta=self.reserve-active.PreReserve; report.Credits=self.credits
    report.Feedback=success and (report.Bonus>0 and 'MATERIAL UTILIZATION EXCEEDS EXPECTATIONS' or 'PRODUCT PASSED INSPECTION') or
        'ACCOUNTING HAS NOTED YOUR MATERIAL EXPENDITURE'
    self.report=report; self.active=nil
    return report
end
