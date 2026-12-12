import os,random,subprocess,pathlib,sys
BIN=pathlib.Path(sys.argv[1]).resolve()

def run(lines, end=True):
    data='\n'.join(map(str,lines+(['8'] if end else [])))+'\n' if lines or end else ''
    p=subprocess.run([BIN],input=data,text=True,capture_output=True,timeout=5,env={**os.environ,'UBSAN_OPTIONS':'halt_on_error=1','ASAN_OPTIONS':'halt_on_error=1'})
    assert p.returncode==0 and not p.stderr, (p.returncode,p.stderr)
    return p.stdout

def reg(q=10,day=3): return [2,1,'','',q,day,'']
def rec(q='',choice=None,sku='',select=''): return [2,2,select,sku,q]+([] if choice is None else [choice])+['']
def inv(a='',b='',save=''): return [5,a,b,save,'']
def place(decision=''): return [3,'',decision,'']
def order(q=4,picked='',prod=''): return [4,'',prod,q,picked,'']
def ship(q='',decision='',select=''): return [6,select,q,decision,'']
def transfer(q,sku=''): return [9,1,1,sku,q,'']
CASES=[]
def case(name, lines, yes=(), no=(), count=()): CASES.append((name, lines,yes,no,count))
case('01-delivery-normal', reg()+rec()+[1,''], ('подготовлены ячейки: B-1-1','принята; партий ждут размещения (пункт 3): 1','резерв 0.00 м³','10 шт. (резерв 0)'))
case('02-distributed-cancel',reg(40)+[2,4,'','',1,''],('резервируем несколько','поставка ПН-0001 отменена','занято 0.24 из 1.20 м³ (резерв 0.00 м³)'),count=(('StorageCell::releaseSpace:',4),))
case('03-unprepared-retry-cancel', [2,1,2,1,20,2,300,3,'',2,2,'','',2,4,'',''], ('места подготовлены не для всех позиций','места по-прежнему не хватает','поставка ПН-0001 отменена','занято 0.24 из 1.20 м³ (резерв 0.00 м³)'), ('Delivery::arrive:',))
case('04-unprepared-retry-success',reg(45)+reg(10)+[2,4,1,'']+rec(),('места подготовлены не для всех позиций','Места подготовлены.','поставка ПН-0002 — принята'))
case('05-bad-sku',reg()+[2,2,'','BAD','MLK-001','',''],('артикул BAD не совпадает','поставка ПН-0001 — принята'))
case('06-accept-discrepancy',reg()+rec(8,1)+[1,''],('поставка ПН-0001 — принята с расхождением','8 шт. (резерв 0)','резерв 0.00 м³','статус расхождение'))
case('07-reject-line',reg()+rec(8,2),('отклонена','принята с расхождением; партий ждут размещения (пункт 3): 0'), ('«Молоко 3,2%», 8 шт.) создана',))
case('08-zero-actual',reg()+rec(0,1),('принята с расхождением; партий ждут размещения (пункт 3): 0',))
case('09-full-receiving-fallback-and-rejection',reg()+rec(400,1)+reg()+rec()+reg()+rec(20,1),('партия','поставка ПН-0002 — принята; партий ждут размещения (пункт 3): 0','нет места для «Молоко 3,2%», позиция не принята','поставка ПН-0003 — принята с расхождением'))
case('10-delivery-dates',reg(1,0)+reg(1,3)+[2,3,'',7,'',7,''],('ожидается сегодня','срок не истёк','ожидается поставок 2, просрочено 0','новых уведомлений: 0'))
case('11-place-empty', [3,''],('Нет партий, ожидающих размещения',),('Warehouse::suggestCell:',))
case('12-place-deny-then-accept',reg()+rec()+place(2)+place(),('размещение не подтверждено','размещено партий 0 из 1','размещено партий 1 из 1','занято 0.44 из 1.20 м³'))
case('13-place-split-all',reg(40)+rec()+[3,'','',1,''],('размещена по частям','размещено партий 1 из 1','занято 1.04 из 1.20 м³','Зона приёмки: 0 парт.'))
case('14-place-split-partial',reg()+rec(80,1)+[3,'','',1,''],('размещено партий 0 из 1','они остаются в зоне приёмки','Зона приёмки: 1 парт.'))
case('15-order-normal',order()+[1,''],('Заказ #1 — укомплектован','осталось 2 шт.','занято 0.16 из 1.20 м³'))
case('16-order-short-resume',order(8)+reg()+rec()+place()+[4,2,1,'',''],('Заказ #1 — комплектуется','Заказ #1 — укомплектован, сейчас отобрано 2 шт.'))
case('17-order-actual-less-cancel',order(4,2)+[4,2,2,'',1,''],('Заказ #1 — комплектуется, сейчас отобрано 2 шт.','товар (2 шт.) возвращён на склад','Зона приёмки: 1 парт.'))
case('18-order-staged-cancel',order()+ship('',2)+[4,2,1,'',6,''],('отгрузка не подтверждена','товар (4 шт.) возвращён на склад','Зона приёмки: 1 парт. | Зона отгрузки: 0 парт.','Нет заказов для отгрузки'))
case('19-cancel-place-full-atomic',order()+reg()+rec(400,1)+reg(50)+[4,2,1,'',6,'','',2,''],('Отмена отложена: для возврата недостаточно места. Заказ сохранён.','отгрузка не подтверждена'),('Заказ #1 отменён;',))
case('20-stocktake-equal',inv(),('позиций 2, закрыто 2, расхождений 0, инвентаризация завершена',))
case('21-stocktake-zero-empty',inv(0,0)+[5,''],('позиций 2, закрыто 2, расхождений 2, инвентаризация завершена','В ячейках нет товара','занято 0.00 из 1.20 м³'))
case('22-stocktake-skip-resume',[5,-1,3,'','',5,'','','8'],('Продолжаем инвентаризацию #1','позиций 2, закрыто 2, расхождений 1, инвентаризация завершена'),count=(('недостача списана',1),('StocktakeSession::StocktakeSession:',1)))
case('23-stocktake-reenter',[5,0,0,2,'','','',''],('позиций 2, закрыто 2, расхождений 0, инвентаризация завершена','занято 0.24 из 1.20 м³'),('недостача списана',))
case('24-stocktake-excess-valid-and-rejected',inv(7,100)+[5,'','',''],('излишек оприходован','Излишек превышает вместимость','учёту 4 шт.','позиций 2, закрыто 2, расхождений 1, инвентаризация завершена'))
case('25-stocktake-withdrawn',inv(-1,'')+transfer(6)+[5,''],('Продолжаем инвентаризацию #1','больше не числится в ячейках; остаток не меняется','позиций 2, закрыто 2, расхождений 0, инвентаризация завершена'))
case('26-ship-no-orders',[6,''],('Нет заказов для отгрузки',),('Shipment::Shipment:',))
case('27-ship-incomplete',order(10)+[6,'',''],('сначала дособерите его',),('Shipment::Shipment:',))
case('28-ship-refuse-retry-no-duplicate',order()+ship('',2)+ship()+[6,''],('отгрузка не подтверждена','продолжаем ранее оформленную отгрузку','Итог: Заказ #1 отгружен.','Нет заказов для отгрузки'),count=(('Shipment::Shipment:',1),('Shipment::dispatch:',1)))
case('29-ship-damage-repick',order()+[6,'',3,'',4,2,1,'','']+ship(),('обнаружено 1 шт. брака','заказ возвращён на комплектацию','укомплектован, сейчас отобрано 1 шт.','Итог: Заказ #1 отгружен.'),count=(('Shipment::Shipment:',1),))
case('30-transfer-success-refusals',transfer(2)+[9,2,1,'']+transfer(5)+transfer(1,'BAD')+[1,''],('Груз #1: Центральный склад → Филиал, MLK-001, 2 шт. — принят.','уменьшено на 2 шт., осталось 4 шт.','неизвестный артикул'),count=((' — отклонён (',2),))
case('31-invalid-input-crlf',['no','5','10001',' 6\r','4','',''],('Пункта «no» нет','Ошибка: нужно целое число','расхождений 0, инвентаризация завершена'))

bad=0
for name,lines,yes,no,count in CASES:
    try:
        text=run(lines)
        errors=[f'missing {x}' for x in yes if x not in text]+[f'unexpected {x}' for x in no if x in text]+[f'{x}: got {text.count(x)}, expected {n}' for x,n in count if text.count(x)!=n]
        assert not errors,errors
        print('PASS',name)
    except Exception as e:
        print('FAIL',name,e);bad+=1
for name,seq,bad_effect in [('EOF-registration',[2,1],'зарегистрирована, срок'),('EOF-picking',[4,'','',''],'сейчас отобрано 4 шт.'),('EOF-stocktake',[5],'инвентаризация завершена.'),('EOF-shipping-confirmation',order()+[6,'',''],'Итог: Заказ #1 отгружен.')]:
    text=run(seq,end=False)
    if bad_effect in text: print('BUG',name,bad_effect);bad+=1
    else: print('PASS',name)
run([],end=False)
if '--fuzz' in sys.argv:
    r=random.Random(345827); alphabet=['',' ','0','1','2','3','4','5','6','7','8','9','-1','-999','300','1000','1001','2147483648','xxx','MLK-001','SGR-001','FLR-002'];
    for _ in range(400): run(r.choices(alphabet,k=r.randrange(5,140)), end=r.choice([False,True]))
    print('PASS 400 seeded random sessions')
print(f'{len(CASES)+5} directed checks; {bad} failures');sys.exit(bool(bad))
