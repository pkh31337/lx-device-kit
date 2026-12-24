# SPDX-License-Identifier: Apache-2.0
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import field


class Trial(unittest.TestCase):
    def fixture(self):
        report=field.new()
        report.update(mode='simulation',lost_records=0,unapproved_access=0)
        for key in field.TESTS:
            report['checks'][key]='observed'
        for i,trial in enumerate(report['connections']):
            trial.update(dict.fromkeys(field.METRICS,12))
            trial.update(board='s3',level=26,att_mtu=23,transfer_ms=i+1,played=True)
        for row in report['beginners']:
            row.update(platform='ios',minutes=30,played=True,help=0,blocked='none')
        return report

    def test_empty_or_mock_does_not_count(self):
        blank=field.summary(field.new())
        self.assertEqual(blank['decision'],'incomplete')
        self.assertTrue(set(field.TESTS).issubset(blank['missing']))
        fake=field.summary(self.fixture())
        self.assertEqual(fake['missing'],['physical measurements'])
        self.assertEqual(fake['observations']['ios']['metrics']['transfer_ms']['median'],8)
        self.assertEqual(fake['beginners_within_target'],3)

    def test_unassigned_trial_cannot_disappear_or_imply_an_os_minimum(self):
        report=self.fixture()
        report['mode']='physical'
        report['connections'].append(dict(field.ROW))
        result=field.summary(report)
        self.assertIn('connection without platform',result['missing'])
        self.assertTrue(result['observations']['android']['minimum_observed'])
        self.assertFalse(result['observations']['ios']['minimum_observed'])
        self.assertEqual(result['observations']['ios']['levels'],[26])

    def test_no_automatic_approval(self):
        report=self.fixture()
        report['mode']='physical'
        self.assertEqual(field.summary(report)['decision'],'ready for human review')
        report['connections'][0]['played']=False
        report['connections'][5]['cancel_ms']=None
        report['beginners'][1]['minutes']=31
        report['unapproved_access']=1
        summary=field.summary(report)
        self.assertEqual(summary['decision'],'incomplete')
        self.assertEqual(summary['observations']['ios']['completed'],4)
        self.assertEqual(summary['observations']['android']['failed'],1)
        self.assertEqual(summary['beginners_within_target'],2)
        self.assertIn('unapproved_access',summary['missing'])

    def test_reject_free_text_and_wrong_types(self):
        for key,value in [('owner','private'),('platform','test-phone'),('max',False),
                          ('played',1),('att_mtu',22),('retries',-1),('cancel_ms',False)]:
            report=self.fixture()
            report['connections'][0][key]=value
            with self.assertRaises(ValueError):
                field.summary(report)
        for key,value in [('kit','different'),('wire',True),('mode','promoted'),
                          ('comment','secret'),('lost_records',False)]:
            with self.assertRaises(ValueError):
                field.summary(dict(self.fixture(),**{key:value}))


if __name__=='__main__':
    unittest.main()
