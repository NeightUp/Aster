-- Exact recovery and settlement arithmetic. Values are whole units except named scrap fields.
local Economy={}
function Economy.Recover(cells,rate,scrap)
    local units=cells*rate
    local combined=scrap+units%RecoveryScale
    return units//RecoveryScale,combined//RecoveryScale,combined%RecoveryScale
end
function Economy.Settle(preReserve,preScrap,material,scrap,success)
    local units=material*RecoveryScale+scrap
    if not success then units=math.min(units,preReserve*RecoveryScale+preScrap) end
    return units//RecoveryScale,units%RecoveryScale
end
function Economy.Compensation(order,consumed,success)
    if not success or order.Category=='TRAINING' then return 0,0 end
    return order.Pay,consumed<=order.Reference.Expenditure and order.EfficiencyBonus or 0
end
