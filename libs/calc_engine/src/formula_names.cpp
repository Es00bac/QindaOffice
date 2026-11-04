// SPDX-License-Identifier: GPL-3.0-or-later
#include "formula_names.h"
#include "functions/functions.h"
#include "sheet_qualifier.h"
#include "workbook.h"
#include <QSet>
namespace QindaOffice::Calc {
std::optional<LocalName> splitLocalName(const QString &text)
{
    const auto bang=text.lastIndexOf(QLatin1Char('!'));
    if(bang<=0 || bang==text.size()-1) return std::nullopt;
    const auto q=splitSheetQualifier(unquotedSheetName(text.left(bang)));
    if(!q || q->external() || !q->last.isEmpty()) return std::nullopt;
    return LocalName{q->first,text.mid(bang+1)};
}
namespace {
NodePtr transform(const NodePtr &node, const std::function<NodePtr(const RangeRef &)> &ref,
                  const std::function<QString(const QString &,bool)> &name, QSet<QString> bound)
{
    if(!node) return node;
    if(node->kind==Node::Kind::Ref) return ref(node->ref);
    if(node->kind==Node::Kind::Name) {
        if(bound.contains(node->text.toUpper())) return node;
        const auto text=name(node->text,false);
        return text==node->text ? node : Node::makeName(text);
    }
    if(node->kind==Node::Kind::Unary) {
        const auto child=transform(node->left,ref,name,bound);
        return child==node->left ? node : Node::makeUnary(node->op,child);
    }
    if(node->kind==Node::Kind::Binary) {
        const auto left=transform(node->left,ref,name,bound), right=transform(node->right,ref,name,bound);
        return left==node->left && right==node->right ? node : Node::makeBinary(node->op,left,right);
    }
    if(node->kind!=Node::Kind::Call) return node;
    auto args=node->args;
    const auto key=node->text.toUpper();
    const bool let=key==QLatin1String("LET") || key==QLatin1String("_XLFN.LET");
    const bool lambda=key==QLatin1String("LAMBDA") || key==QLatin1String("_XLFN.LAMBDA");
    for(qsizetype i=0;i<args.size();++i) {
        const bool declaration=(let && i%2==0 && i+1<args.size()) || (lambda && i+1<args.size());
        if(declaration) {
            // LET's variable enters scope only after its initializer.
            if(lambda && args.at(i) && args.at(i)->kind==Node::Kind::Name) bound.insert(args.at(i)->text.toUpper());
            continue;
        }
        args[i]=transform(args.at(i),ref,name,bound);
        if(let && i%2==1 && node->args.at(i-1) && node->args.at(i-1)->kind==Node::Kind::Name)
            bound.insert(node->args.at(i-1)->text.toUpper());
    }
    const auto text=bound.contains(key) || let || lambda ? node->text : name(node->text,true);
    return args==node->args && text==node->text ? node : Node::makeCall(text,args);
}
}
NodePtr transformFormulaReferences(const NodePtr &node, const std::function<NodePtr(const RangeRef &)> &reference,
                                   const std::function<QString(const QString &,bool)> &name)
{
    return transform(node,reference,name,{});
}
NodePtr qualifyFormulaContext(const Workbook &book, const NodePtr &node, qint32 sheet, bool references)
{
    const auto prefix=quotedSheetName(book.sheetName(sheet))+QLatin1Char('!');
    return transformFormulaReferences(node,[&](RangeRef ref) {
        if(references && ref.sheet.isEmpty() && !ref.isExternal() && !ref.isSpan()) ref.sheet=quotedSheetName(book.sheetName(sheet));
        return Node::makeRef(ref);
    },[&](const QString &name,bool call) {
        if(name.contains(QLatin1Char('!')) || (call && functionRegistry().contains(name.toUpper()))) return name;
        // Do not evaluate/expand the body here: it may recursively name itself.
        bool known=book.namedRange(name).has_value();
        for(const auto &entry:book.definedNames())
            if((entry.sheet<0 || entry.sheet==sheet) && entry.name.compare(name,Qt::CaseInsensitive)==0) known=true;
        return known ? prefix+name : name;
    });
}
} // namespace QindaOffice::Calc
