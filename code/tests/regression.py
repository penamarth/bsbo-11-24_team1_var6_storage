import subprocess, sys

def run(lines):
    return subprocess.run([sys.argv[1]], input='\n'.join(map(str, [*lines, 8]))+'\n',
                          text=True, capture_output=True, check=True, timeout=5).stdout

def delivery(lines):
    return [2,1,len(lines), *(x for line in lines for x in line),3,'']

def mixed_delivery():
    for strategy in (1,2):
        for lines in ([(1,1),(2,18)], [(2,18),(1,1)]):
            text=run([0,strategy,'']+delivery(lines)+[2,2,'','','','','','','1',''])
            assert 'поставка ПН-0001 — принята; партий ждут размещения (пункт 3): 2' in text
            assert 'резерв 0.00 м³), партий: 2' in text.split('поставка ПН-0001 — принята')[-1]
    # После освобождения чужого резерва подбираем места заново, включая свой резерв молока.
    text=run(delivery([(1,15)])+delivery([(1,1),(2,18)])+[2,4,1,'',2,2,'','','','','','','1',''])
    assert 'места подготовлены не для всех позиций' in text
    assert 'поставка ПН-0002 — принята; партий ждут размещения (пункт 3): 2' in text

def shipment():
    text=run([4,'','',4,'','',6,'',3,'',4,2,1,'','',6,'','',2,'',6,'','','',''])
    statuses=[l.rsplit('статус ',1)[-1] for l in text.splitlines() if 'Расходная накладная РН-0001' in l]
    assert statuses==['расхождение.', 'готова к отправке.', 'завершена.'], statuses
    assert text.count('Shipment::Shipment:')==1

def stocktake():
    text=run([5,10,4,'','',5,-1,'','',9,1,1,'',6,'',5,''])
    rows=[l for l in text.splitlines() if 'StocktakeItem::printInfo:' in l and 'Молоко' in l]
    assert len(rows)==3 and 'фактически 10 шт.' in rows[0]
    assert 'факт не указан' in rows[1] and 'факт не указан' in rows[2]
    assert 'закрыто 1, расхождений 0' in text and 'закрыто 2, расхождений 0' in text

def mixed_placement():
    for strategy in (1,2):
        for lines in ([(1,1),(2,18)], [(2,18),(1,1)]):
            text=run([0,strategy,'']+delivery(lines)+[2,2,'','','','','','',3,'','','',1,''])
            assert 'размещено партий 2 из 2' in text
            assert 'зона «Зона приёмки» | занято 0.00 из 8.00 м³ | партий 0' in text
            assert 'Ячейки: занято 1.16 из 1.20 м³ (резерв 0.00 м³)' in text


def cancellation_layout():
    # У буфера осталось 0.04 м³, у ячеек после резерва — 0.03 м³.
    text=run([4,2,1,2,3,1,'','','']+delivery([(1,1)])+[2,2,'','',398,1,'']
             +delivery([(2,18),(1,2),(3,2)])+[4,2,1,'',1,''])
    assert 'Заказ #1 отменён; товар (3 шт.) возвращён на склад.' in text
    assert 'ячейка A-1-1 | занято 0.11 из 0.15 м³ | резерв 0.04 м³ | партий 2' in text
    assert 'зона «Зона приёмки» | занято 8.00 из 8.00 м³ | партий 2' in text
    assert 'Заказ #1:' not in text.split('Заказ #1 отменён;')[-1]

def transfer_in_transit():
    text=run([9,1,1,'',2,'',9,3,'',9,2,1,'',9,2,1,'',3,2,'','',''])
    assert 'Груз #1: Центральный склад → Филиал, MLK-001, 2 шт. — в пути.' in text
    assert 'Груз #1: Центральный склад → Филиал, MLK-001, 2 шт. — принят.' in text
    assert text.count('размещена в зоне «Зона приёмки»') == 1
    assert 'размещено партий 1 из 1' in text

failed=False
for test in (mixed_delivery, shipment, stocktake, mixed_placement, cancellation_layout, transfer_in_transit):
    try:
        test()
        print('PASS',test.__name__)
    except AssertionError as error:
        print('FAIL',test.__name__,error)
        failed=True
sys.exit(failed)
